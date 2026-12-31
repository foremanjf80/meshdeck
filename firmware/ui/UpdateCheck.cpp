#include "UpdateCheck.h"
#include "UITask.h"
#include "Theme.h"
#include "../Battery.h"
#include <SPIFFS.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <esp_ota_ops.h>
#include <esp_app_format.h>
#include <esp_heap_caps.h>
#include <esp_system.h>
#include <mbedtls/platform.h>
#include <new>
#include <stddef.h>
#include <string.h>
#include <ctype.h>

/*
 * Update check, install and rollback.
 *
 * WHAT IS COMPARED. The web flasher (GitHub Pages, rebuilt from main on every
 * merge) serves, next to the -full.bin images its manifests point at, the
 * plain app images: meshdeck.bin (stable) and meshdeck-beta.bin (beta), the
 * same bytes the full image holds at 0x10000.
 *
 * Release number: CI stamps MESHDECK_VERSION into the manifests' "version"
 * (manifest.json, manifest-beta.json), so the check reads that too and
 * compares its x.y.z with this build's MESHDECK_VERSION: a higher one is a
 * new release ("New release 1.3.0"), the same one with a different build is
 * a newer (or other) build of that release - main moves on between releases.
 * If the manifest can't be read, only the build comparison below is used.
 *
 * Build: the check reads the first 288 bytes of the app image (an HTTP Range request)
 * and compares the app description's app_elf_sha256 - the SHA-256 of the
 * build's ELF, written into every image by esptool - with this build's own.
 * Same hash = the very same build. A different one is "new" if the file was
 * published (Last-Modified) after this build was compiled. The app
 * description's own date/time come from the prebuilt Arduino core (always
 * "Mar 5 2024"), so they can't be used. Size and date for the screen come
 * from the HTTP headers.
 *
 * INSTALL. Only when the user picks Install on the screen. The app image is
 * fetched over HTTPS (server certificate checked against the roots below;
 * TLS buffers in PSRAM) and written as it arrives into the other app slot
 * with esp_ota_write (sectors erased as they're reached), a slice per UI loop
 * pass, from a 16 KB PSRAM buffer. The first bytes must carry the hash that
 * was checked (else the flasher changed in between), every byte must arrive
 * (Content-Length = checked size), the image must hold MeshDeck's version
 * mark, and esp_ota_end() must pass ESP-IDF's image check (checksum and the
 * appended SHA-256). Only then is the boot slot switched and the T-Deck
 * restarted. Anything short of that leaves the running build in place.
 *
 * ROLLBACK. The bootloader in MeshDeck images (Arduino-ESP32 2.0.17, IDF
 * 4.4.7) is built with CONFIG_BOOTLOADER_APP_ROLLBACK_ENABLE: a freshly
 * installed build boots "pending verify", and if it is reset before it marks
 * itself valid the bootloader marks it aborted and boots the previous slot.
 * Arduino marks every build valid before setup() unless verifyRollbackLater()
 * says otherwise - so it does (below), and loop() marks this build valid once
 * the UI has run for UPD_CONFIRM_MS. A deliberate restart after the UI is up
 * (Terminal reboot, restore) marks it valid first, and so does opening either
 * update screen. This covers the browser and SD-card updates of Settings >
 * Update firmware too: whatever installed it, a new build is on trial.
 *
 * Limits: the trial is the first UPD_CONFIRM_MS after the UI comes up. A
 * build that crashes later is kept; switching the T-Deck off (or a flat
 * battery) inside that window also counts as a failed start and goes back.
 * A rollback needs the previous build still in the other slot, which it is
 * until the next update. Flashing over USB (web flasher) resets all this.
 */

#define UPD_CFG_FILE  "/update.cfg"
#define UPD_HOST      "meshdeck-os.github.io"
#define UPD_BASE      "https://" UPD_HOST "/meshdeck/"
#define UPD_HEAD      288             // image header + first segment header + app description
#define UPD_DESC_OFF  (sizeof(esp_image_header_t) + sizeof(esp_image_segment_header_t))   // 0x20
#define UPD_SHA_OFF   (UPD_DESC_OFF + offsetof(esp_app_desc_t, app_elf_sha256))          // 0xb0
#define UPD_BUF       (16 * 1024)     // download slice (PSRAM)
#define UPD_SLICE_MS  60              // per UI loop pass
#define UPD_IDLE_MS   20000           // no data this long: stop
#define UPD_RESTART_MS 2000
#define UPD_MIN_SIZE  0x10000
#define UPD_DAY_S     86400UL
#define UPD_DAY_MS    (UPD_DAY_S * 1000UL)
#define UPD_RETRY_MS  3600000UL       // daily check failed: try again in an hour
#define UPD_IDLE_USER 60000UL         // daily check only after a minute without input
#define UPD_FIRST_MS  120000UL        // ...and not in the first two minutes after boot
#define CLOCK_VALID   1700000000UL    // epochs before this: the clock isn't set

static_assert(UPD_SHA_OFF == 0xb0, "app_elf_sha256 offset in an ESP32 app image");

// Root certificates the flasher's server certificate may chain to: Let's
// Encrypt (now, X1/YR; X2/YE for its ECDSA chains) and the CAs GitHub Pages
// used before (DigiCert, Sectigo via USERTrust). The clock isn't needed:
// this mbedTLS build doesn't check certificate dates.
static const char UPD_ROOTS[] =
  // ISRG Root X1
  "-----BEGIN CERTIFICATE-----\n"
  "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\n"
  "-----END CERTIFICATE-----\n"
  // ISRG Root X2
  "-----BEGIN CERTIFICATE-----\n"
  "MIICGzCCAaGgAwIBAgIQQdKd0XLq7qeAwSxs6S+HUjAKBggqhkjOPQQDAzBPMQsw\n"
  "CQYDVQQGEwJVUzEpMCcGA1UEChMgSW50ZXJuZXQgU2VjdXJpdHkgUmVzZWFyY2gg\n"
  "R3JvdXAxFTATBgNVBAMTDElTUkcgUm9vdCBYMjAeFw0yMDA5MDQwMDAwMDBaFw00\n"
  "MDA5MTcxNjAwMDBaME8xCzAJBgNVBAYTAlVTMSkwJwYDVQQKEyBJbnRlcm5ldCBT\n"
  "ZWN1cml0eSBSZXNlYXJjaCBHcm91cDEVMBMGA1UEAxMMSVNSRyBSb290IFgyMHYw\n"
  "EAYHKoZIzj0CAQYFK4EEACIDYgAEzZvVn4CDCuwJSvMWSj5cz3es3mcFDR0HttwW\n"
  "+1qLFNvicWDEukWVEYmO6gbf9yoWHKS5xcUy4APgHoIYOIvXRdgKam7mAHf7AlF9\n"
  "ItgKbppbd9/w+kHsOdx1ymgHDB/qo0IwQDAOBgNVHQ8BAf8EBAMCAQYwDwYDVR0T\n"
  "AQH/BAUwAwEB/zAdBgNVHQ4EFgQUfEKWrt5LSDv6kviejM9ti6lyN5UwCgYIKoZI\n"
  "zj0EAwMDaAAwZQIwe3lORlCEwkSHRhtFcP9Ymd70/aTSVaYgLXTWNLxBo1BfASdW\n"
  "tL4ndQavEi51mI38AjEAi/V3bNTIZargCyzuFJ0nN6T5U6VR5CmD1/iQMVtCnwr1\n"
  "/q4AaOeMSQ+2b1tbFfLn\n"
  "-----END CERTIFICATE-----\n"
  // Root YR
  "-----BEGIN CERTIFICATE-----\n"
  "MIIFKTCCAxGgAwIBAgIRAOxGNJNgz0sP+KmC2Tqpyj0wDQYJKoZIhvcNAQELBQAw\n"
  "LjELMAkGA1UEBhMCVVMxDTALBgNVBAoTBElTUkcxEDAOBgNVBAMTB1Jvb3QgWVIw\n"
  "HhcNMjUwOTAzMDAwMDAwWhcNNDUwOTAyMjM1OTU5WjAuMQswCQYDVQQGEwJVUzEN\n"
  "MAsGA1UEChMESVNSRzEQMA4GA1UEAxMHUm9vdCBZUjCCAiIwDQYJKoZIhvcNAQEB\n"
  "BQADggIPADCCAgoCggIBANvGJnN78CTJdWL3+eGfsLN5TrNBJs+VH9hRXqRbwxu9\n"
  "sGNiB0BD1fcOxbSUQCJIM1xE13Db+5Cw1w0s0EBYsvuIP/6joF0w8cuImbgR1OGg\n"
  "YbSQ4OpzI+DG8SGuTlcE873OCS+kh3srlo6vl43M5OJg4Aeo1sfHp6kTJDoIiFBN\n"
  "JAY+OKfX/FUvYKuhjT+no49lmqmupSBI5PkBQiqrEGtWU5uxU/cQWHGu8jSjFBzn\n"
  "ZqvbNPLMXMLFxCb3WTfrJBXXjqvWG+v4bjzxjjeAtOlU7qarRDvNOyAuQYLln904\n"
  "M+faKx8hnLCpJ15ZqaEgcNlY+9MMWcC5yvL2A2j3l9+2buggZX+dOE91zYmIdawT\n"
  "vSZuVvlbRrAlLxIB6pwMBjneXCjYQ8+3BCCjssbSNpZU3hTcBDdhfAlEDlYr6pEa\n"
  "tnMdmDT5BqnKC92bd0EhM1fbLHioLccLCuievT8ZkPhZrq7Mii7gNXAcUEAR8+lz\n"
  "Yal+9zTg7C5DALyVOeG/CqfRAMn1KSHCR0NSA6P8tn/mGRlnCct5rtVCLnVySVpU\n"
  "6H1qGg3DgTOuskf8eahTMiYbI5ezPJmO5ertalskQ1utp74+eDy92PI4ftHKTbq9\n"
  "IWhH4YZKh3WnJEIt+oQvlYZbY8tpEroKrFB6PFGzrJIDRyts4HqvuH52RFj2zv/B\n"
  "AgMBAAGjQjBAMA4GA1UdDwEB/wQEAwIBBjAPBgNVHRMBAf8EBTADAQH/MB0GA1Ud\n"
  "DgQWBBTe51tg0CJtQCh9Pw0B/qS1UrRRlDANBgkqhkiG9w0BAQsFAAOCAgEAWHnf\n"
  "713Bdkq7t5yN2dNIgQakUb94X9WuyhMEHHkgx4oDpSUlnG0w4g94MoqaEUE31ZjR\n"
  "LU7L5LD1g9ujFHTQu8AD215AHMVQFbm6j8hQxdXHAzDajFNQnOlDJrLjzIx176oy\n"
  "AjvUtejZx2NNmdb5fd0WGVGsCdoAJ3N8ozo7ajE8t6vfxStZb4BQ9WYJGHUDrv2N\n"
  "i5tJF6CNiPnlzs3BUfECRbE4JSk+jvy8+VoGiFE8qsH/j78x2fjgQhAQFV7P7Zxy\n"
  "dBTZ1wEkNpZNW2qnaK1SKBLa+xf6E06YRIq5uaI+HWH8SY1y5VbRgzq40EKg3yxP\n"
  "06fz+uYAUIFJoLNfhwRCc3Q6pQVuMX3yAjHAes4gk4moGcLQ5p7HAh39yeylZc1J\n"
  "41sx/jKwLIkPE6Rr1Nf4pxdsxf9SA4yOEiAkDgq04DVxn8hgYFdUtBCuiuVC2heA\n"
  "EiqVEa+8QZjuw8Gj0EbHXcRd1nInvGqRS1o9Is7YBdQN57X1AYveGBNNqjICSb7c\n"
  "awuw1EawTDrs13VUlJVEsbQ0/O/1aaV73mCdOQ8azqL2KTv1Ewu1xbquE2S+kdQU\n"
  "To9TUwat3wUA6cwXh1EfpS/3fJ0aGah5hdpRyoCLDlsSn8tkrjMfFFX0viC+GxHc\n"
  "sI1ANRYvqSFC2X1VRZfDg+wD6E21BccmifG4yWc=\n"
  "-----END CERTIFICATE-----\n"
  // Root YE
  "-----BEGIN CERTIFICATE-----\n"
  "MIIB2TCCAWCgAwIBAgIRAKQCa6LvbHwg1AR+XmWmk4AwCgYIKoZIzj0EAwMwLjEL\n"
  "MAkGA1UEBhMCVVMxDTALBgNVBAoTBElTUkcxEDAOBgNVBAMTB1Jvb3QgWUUwHhcN\n"
  "MjUwOTAzMDAwMDAwWhcNNDUwOTAyMjM1OTU5WjAuMQswCQYDVQQGEwJVUzENMAsG\n"
  "A1UEChMESVNSRzEQMA4GA1UEAxMHUm9vdCBZRTB2MBAGByqGSM49AgEGBSuBBAAi\n"
  "A2IABDwS/6vhrcVqcbBo+wgdI3fwn9x7DNJJOY/lTOti0vkwuRN87RhEhTH17E7X\n"
  "yFjWsPYhIPt/wzOqxTd2b+4ZJNy9ID04YywF9U5zasDVyGSNErVNtz8uSGh5izW8\n"
  "7j77GaNCMEAwDgYDVR0PAQH/BAQDAgEGMA8GA1UdEwEB/wQFMAMBAf8wHQYDVR0O\n"
  "BBYEFKPIJlqOoUzQNWP8myPIOq5W809WMAoGCCqGSM49BAMDA2cAMGQCMHhMr8N9\n"
  "LdL1VQKs9BdV81r76eXRB6mtjuNjzk6/lBsPNToWLTDzGYgtQKO1jl63uAIwGV7m\n"
  "onyF377c+MM1oqVNs17sgu7F9YKZwgLmVbeOMDbKAXHtKMDLbiGllCcs8f47\n"
  "-----END CERTIFICATE-----\n"
  // DigiCert Global Root G2
  "-----BEGIN CERTIFICATE-----\n"
  "MIIDjjCCAnagAwIBAgIQAzrx5qcRqaC7KGSxHQn65TANBgkqhkiG9w0BAQsFADBh\n"
  "MQswCQYDVQQGEwJVUzEVMBMGA1UEChMMRGlnaUNlcnQgSW5jMRkwFwYDVQQLExB3\n"
  "d3cuZGlnaWNlcnQuY29tMSAwHgYDVQQDExdEaWdpQ2VydCBHbG9iYWwgUm9vdCBH\n"
  "MjAeFw0xMzA4MDExMjAwMDBaFw0zODAxMTUxMjAwMDBaMGExCzAJBgNVBAYTAlVT\n"
  "MRUwEwYDVQQKEwxEaWdpQ2VydCBJbmMxGTAXBgNVBAsTEHd3dy5kaWdpY2VydC5j\n"
  "b20xIDAeBgNVBAMTF0RpZ2lDZXJ0IEdsb2JhbCBSb290IEcyMIIBIjANBgkqhkiG\n"
  "9w0BAQEFAAOCAQ8AMIIBCgKCAQEAuzfNNNx7a8myaJCtSnX/RrohCgiN9RlUyfuI\n"
  "2/Ou8jqJkTx65qsGGmvPrC3oXgkkRLpimn7Wo6h+4FR1IAWsULecYxpsMNzaHxmx\n"
  "1x7e/dfgy5SDN67sH0NO3Xss0r0upS/kqbitOtSZpLYl6ZtrAGCSYP9PIUkY92eQ\n"
  "q2EGnI/yuum06ZIya7XzV+hdG82MHauVBJVJ8zUtluNJbd134/tJS7SsVQepj5Wz\n"
  "tCO7TG1F8PapspUwtP1MVYwnSlcUfIKdzXOS0xZKBgyMUNGPHgm+F6HmIcr9g+UQ\n"
  "vIOlCsRnKPZzFBQ9RnbDhxSJITRNrw9FDKZJobq7nMWxM4MphQIDAQABo0IwQDAP\n"
  "BgNVHRMBAf8EBTADAQH/MA4GA1UdDwEB/wQEAwIBhjAdBgNVHQ4EFgQUTiJUIBiV\n"
  "5uNu5g/6+rkS7QYXjzkwDQYJKoZIhvcNAQELBQADggEBAGBnKJRvDkhj6zHd6mcY\n"
  "1Yl9PMWLSn/pvtsrF9+wX3N3KjITOYFnQoQj8kVnNeyIv/iPsGEMNKSuIEyExtv4\n"
  "NeF22d+mQrvHRAiGfzZ0JFrabA0UWTW98kndth/Jsw1HKj2ZL7tcu7XUIOGZX1NG\n"
  "Fdtom/DzMNU+MeKNhJ7jitralj41E6Vf8PlwUHBHQRFXGU7Aj64GxJUTFy8bJZ91\n"
  "8rGOmaFvE7FBcf6IKshPECBV1/MUReXgRPTqh5Uykw7+U0b6LJ3/iyK5S9kJRaTe\n"
  "pLiaWN0bfVKfjllDiIGknibVb63dDcY3fe0Dkhvld1927jyNxF1WW6LZZm6zNTfl\n"
  "MrY=\n"
  "-----END CERTIFICATE-----\n"
  // USERTrust RSA Certification Authority
  "-----BEGIN CERTIFICATE-----\n"
  "MIIF3jCCA8agAwIBAgIQAf1tMPyjylGoG7xkDjUDLTANBgkqhkiG9w0BAQwFADCB\n"
  "iDELMAkGA1UEBhMCVVMxEzARBgNVBAgTCk5ldyBKZXJzZXkxFDASBgNVBAcTC0pl\n"
  "cnNleSBDaXR5MR4wHAYDVQQKExVUaGUgVVNFUlRSVVNUIE5ldHdvcmsxLjAsBgNV\n"
  "BAMTJVVTRVJUcnVzdCBSU0EgQ2VydGlmaWNhdGlvbiBBdXRob3JpdHkwHhcNMTAw\n"
  "MjAxMDAwMDAwWhcNMzgwMTE4MjM1OTU5WjCBiDELMAkGA1UEBhMCVVMxEzARBgNV\n"
  "BAgTCk5ldyBKZXJzZXkxFDASBgNVBAcTC0plcnNleSBDaXR5MR4wHAYDVQQKExVU\n"
  "aGUgVVNFUlRSVVNUIE5ldHdvcmsxLjAsBgNVBAMTJVVTRVJUcnVzdCBSU0EgQ2Vy\n"
  "dGlmaWNhdGlvbiBBdXRob3JpdHkwggIiMA0GCSqGSIb3DQEBAQUAA4ICDwAwggIK\n"
  "AoICAQCAEmUXNg7D2wiz0KxXDXbtzSfTTK1Qg2HiqiBNCS1kCdzOiZ/MPans9s/B\n"
  "3PHTsdZ7NygRK0faOca8Ohm0X6a9fZ2jY0K2dvKpOyuR+OJv0OwWIJAJPuLodMkY\n"
  "tJHUYmTbf6MG8YgYapAiPLz+E/CHFHv25B+O1ORRxhFnRghRy4YUVD+8M/5+bJz/\n"
  "Fp0YvVGONaanZshyZ9shZrHUm3gDwFA66Mzw3LyeTP6vBZY1H1dat//O+T23LLb2\n"
  "VN3I5xI6Ta5MirdcmrS3ID3KfyI0rn47aGYBROcBTkZTmzNg95S+UzeQc0PzMsNT\n"
  "79uq/nROacdrjGCT3sTHDN/hMq7MkztReJVni+49Vv4M0GkPGw/zJSZrM233bkf6\n"
  "c0Plfg6lZrEpfDKEY1WJxA3Bk1QwGROs0303p+tdOmw1XNtB1xLaqUkL39iAigmT\n"
  "Yo61Zs8liM2EuLE/pDkP2QKe6xJMlXzzawWpXhaDzLhn4ugTncxbgtNMs+1b/97l\n"
  "c6wjOy0AvzVVdAlJ2ElYGn+SNuZRkg7zJn0cTRe8yexDJtC/QV9AqURE9JnnV4ee\n"
  "UB9XVKg+/XRjL7FQZQnmWEIuQxpMtPAlR1n6BB6T1CZGSlCBst6+eLf8ZxXhyVeE\n"
  "Hg9j1uliutZfVS7qXMYoCAQlObgOK6nyTJccBz8NUvXt7y+CDwIDAQABo0IwQDAd\n"
  "BgNVHQ4EFgQUU3m/WqorSs9UgOHYm8Cd8rIDZsswDgYDVR0PAQH/BAQDAgEGMA8G\n"
  "A1UdEwEB/wQFMAMBAf8wDQYJKoZIhvcNAQEMBQADggIBAFzUfA3P9wF9QZllDHPF\n"
  "Up/L+M+ZBn8b2kMVn54CVVeWFPFSPCeHlCjtHzoBN6J2/FNQwISbxmtOuowhT6KO\n"
  "VWKR82kV2LyI48SqC/3vqOlLVSoGIG1VeCkZ7l8wXEskEVX/JJpuXior7gtNn3/3\n"
  "ATiUFJVDBwn7YKnuHKsSjKCaXqeYalltiz8I+8jRRa8YFWSQEg9zKC7F4iRO/Fjs\n"
  "8PRF/iKz6y+O0tlFYQXBl2+odnKPi4w2r78NBc5xjeambx9spnFixdjQg3IM8WcR\n"
  "iQycE0xyNN+81XHfqnHd4blsjDwSXWXavVcStkNr/+XeTWYRUc+ZruwXtuhxkYze\n"
  "Sf7dNXGiFSeUHM9h4ya7b6NnJSFd5t0dCy5oGzuCr+yDZ4XUmFF0sbmZgIn/f3gZ\n"
  "XHlKYC6SQK5MNyosycdiyA5d9zZbyuAlJQG03RoHnHcAP9Dc1ew91Pq7P8yF1m9/\n"
  "qS3fuQL39ZeatTXaw2ewh0qpKJ4jjv9cJ2vhsE/zB+4ALtRZh8tSQZXq9EfX7mRB\n"
  "VXyNWQKV3WKdwrnuWih0hKWbt5DHDAff9Yk2dDLWKMGwsAvgnEzDHNb842m1R0aB\n"
  "L6KCq9NjRHDEjf8tM7qtj3u1cIiuPhnPQCjY/MiQu12ZIvVS5ljFH4gxQ+6IHdfG\n"
  "jjxDah2nGN59PRbxYvnKkKj9\n"
  "-----END CERTIFICATE-----\n"
  // USERTrust ECC Certification Authority
  "-----BEGIN CERTIFICATE-----\n"
  "MIICjzCCAhWgAwIBAgIQXIuZxVqUxdJxVt7NiYDMJjAKBggqhkjOPQQDAzCBiDEL\n"
  "MAkGA1UEBhMCVVMxEzARBgNVBAgTCk5ldyBKZXJzZXkxFDASBgNVBAcTC0plcnNl\n"
  "eSBDaXR5MR4wHAYDVQQKExVUaGUgVVNFUlRSVVNUIE5ldHdvcmsxLjAsBgNVBAMT\n"
  "JVVTRVJUcnVzdCBFQ0MgQ2VydGlmaWNhdGlvbiBBdXRob3JpdHkwHhcNMTAwMjAx\n"
  "MDAwMDAwWhcNMzgwMTE4MjM1OTU5WjCBiDELMAkGA1UEBhMCVVMxEzARBgNVBAgT\n"
  "Ck5ldyBKZXJzZXkxFDASBgNVBAcTC0plcnNleSBDaXR5MR4wHAYDVQQKExVUaGUg\n"
  "VVNFUlRSVVNUIE5ldHdvcmsxLjAsBgNVBAMTJVVTRVJUcnVzdCBFQ0MgQ2VydGlm\n"
  "aWNhdGlvbiBBdXRob3JpdHkwdjAQBgcqhkjOPQIBBgUrgQQAIgNiAAQarFRaqflo\n"
  "I+d61SRvU8Za2EurxtW20eZzca7dnNYMYf3boIkDuAUU7FfO7l0/4iGzzvfUinng\n"
  "o4N+LZfQYcTxmdwlkWOrfzCjtHDix6EznPO/LlxTsV+zfTJ/ijTjeXmjQjBAMB0G\n"
  "A1UdDgQWBBQ64QmG1M8ZwpZ2dEl23OA1xmNjmjAOBgNVHQ8BAf8EBAMCAQYwDwYD\n"
  "VR0TAQH/BAUwAwEB/zAKBggqhkjOPQQDAwNoADBlAjA2Z6EWCNzklwBBHU6+4WMB\n"
  "zzuqQhFkoJ2UOQIReVx7Hfpkue4WQrO/isIJxOzksU0CMQDpKmFHjFJKS04YcPbW\n"
  "RNZu9YO6bVi9JNlWSOrvxKJGgYhqOkbRqZtNyWHa0V1Xahg=\n"
  "-----END CERTIFICATE-----\n";

extern const char MD_FW_TAG[];        // "MeshDeck-firmware:<version>", UpdateScreen.cpp

// ---------------------------------------------------------------- rollback

// Arduino's initArduino() would mark a new build valid before setup() runs.
extern "C" bool verifyRollbackLater() { return true; }

static bool     s_pending = false;   // this build boots on trial (ESP_OTA_IMG_PENDING_VERIFY)
static bool     s_ui_up = false;
static uint32_t s_begin_ms = 0;
static bool     s_rb_notice = false; // the previous update was rolled back: say so

static void markGood() {
  if (!s_pending) return;
  if (esp_ota_mark_app_valid_cancel_rollback() == ESP_OK) s_pending = false;
}

// esp_restart() (ESP.restart) runs this; a crash, a watchdog or a power cut
// don't. Not once another build is set to boot: the mark goes to the newest
// boot entry, which would then be the new build, never tried.
static void onRestart() {
  if (s_ui_up && esp_ota_get_boot_partition() == esp_ota_get_running_partition()) markGood();
}

// ---------------------------------------------------------------- options

namespace UpdCheck {

Cfg cfg = { 1, 0, 0, 0, 0, { 0 } };

static void loadCfg() {
  File f = SPIFFS.open(UPD_CFG_FILE, "r");
  if (!f) return;
  Cfg c = cfg;
  f.read((uint8_t*)&c, sizeof(c));
  f.close();
  if (c.ver != 1) return;
  if (c.chan > 2) c.chan = 0;
  c.daily = c.daily ? 1 : 0;
  c.rb_noted = c.rb_noted ? 1 : 0;
  cfg = c;
}

static void saveCfg() {
  File f = SPIFFS.open(UPD_CFG_FILE, "w");
  if (!f) return;
  f.write((const uint8_t*)&cfg, sizeof(cfg));
  f.close();
}

bool buildIsBeta() {
#ifdef MESHDECK_BETA
  return true;
#else
  return false;
#endif
}

Channel channel() {
  if (cfg.chan == 1) return CH_STABLE;
  if (cfg.chan == 2) return CH_BETA;
  return buildIsBeta() ? CH_BETA : CH_STABLE;
}

void setChannel(Channel ch) {
  // this build's own channel is stored as "follow the build"
  cfg.chan = (ch == CH_BETA) == buildIsBeta() ? 0 : (ch == CH_BETA ? 2 : 1);
  saveCfg();
}

const char* channelName(Channel ch) { return ch == CH_BETA ? "Beta" : "Stable"; }

void setDaily(bool on) {
  cfg.daily = on ? 1 : 0;
  saveCfg();
}

// ---------------------------------------------------------------- HTTPS

// mbedTLS allocates from internal RAM by default, which BLE + WiFi leave
// short (see UITask's map downloads): point it at PSRAM while a session runs.
static void* psCalloc(size_t n, size_t size) {
  void* p = heap_caps_calloc(n, size, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
  return p ? p : heap_caps_calloc(n, size, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
}
static void* inCalloc(size_t n, size_t size) {          // = the prebuilt default
  return heap_caps_calloc(n, size, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
}
static void anyFree(void* p) { heap_caps_free(p); }

template <class T> static T* psNew() {
  void* m = heap_caps_malloc(sizeof(T), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
  if (!m) m = heap_caps_malloc(sizeof(T), MALLOC_CAP_8BIT);
  return m ? new (m) T() : nullptr;
}
template <class T> static void psDel(T*& p) {
  if (!p) return;
  p->~T();
  heap_caps_free(p);
  p = nullptr;
}

static WiFiClientSecure* s_tls = nullptr;
static HTTPClient*       s_http = nullptr;

static void netClose() {
  if (s_http) s_http->end();
  psDel(s_http);
  psDel(s_tls);
  mbedtls_platform_set_calloc_free(inCalloc, anyFree);
}

static bool netOpen() {
  netClose();
  mbedtls_platform_set_calloc_free(psCalloc, anyFree);
  s_tls = psNew<WiFiClientSecure>();
  s_http = psNew<HTTPClient>();
  if (!s_tls || !s_http) { netClose(); return false; }
  s_tls->setCACert(UPD_ROOTS);
  return true;
}

static const char* hostCheck(UITask& ui) {
  IPAddress ip;
  if (WiFi.hostByName(UPD_HOST, ip) == 1) return nullptr;
  ui.termLog(C_TERM_ERR, "update: DNS lookup of " UPD_HOST " failed (DNS %s)", WiFi.dnsIP().toString().c_str());
  return "Can't look up the flasher site (DNS)";
}

// GET (bytes 0..last if last > 0), 15 s to connect, one retry if the
// connection itself failed
static int httpGet(UITask& ui, const char* url, int last, uint32_t& ms) {
  static const char* HDRS[] = { "Last-Modified", "Content-Range" };
  int code = -1;
  for (int attempt = 0; attempt < 2; attempt++) {
    if (attempt) { s_http->end(); ui.termLog(C_TERM_SYS, "update: connection failed, trying again"); delay(500); }
    if (!s_http->begin(*s_tls, url)) return HTTPC_ERROR_CONNECTION_REFUSED;
    s_http->setReuse(false);
    s_http->collectHeaders(HDRS, 2);
    s_http->setConnectTimeout(15000);
    s_http->setTimeout(15000);
    if (last > 0) {
      char r[32];
      snprintf(r, sizeof(r), "bytes=0-%d", last);
      s_http->addHeader("Range", r);
    }
    const uint32_t t0 = millis();
    code = s_http->GET();
    ms = millis() - t0;
    if (code > 0) break;
  }
  return code;
}

// reads exactly n bytes (true) unless the server goes quiet for 15 s
static bool readFull(uint8_t* b, size_t n) {
  WiFiClient* st = s_http->getStreamPtr();
  size_t got = 0;
  uint32_t last = millis();
  while (st && got < n && millis() - last < 15000) {
    int r = st->available() ? st->read(b + got, n - got) : 0;
    if (r > 0) { got += r; last = millis(); }
    else if (!s_http->connected() && !st->available()) break;
    else delay(2);
  }
  return got == n;
}

static const char* fileName(Channel ch) { return ch == CH_BETA ? "meshdeck-beta.bin" : "meshdeck.bin"; }

// nullptr if b (UPD_HEAD bytes) starts an ESP32-S3 app image
static const char* headCheck(const uint8_t* b) {
  if (b[0] != ESP_IMAGE_HEADER_MAGIC) return "The flasher's file isn't a firmware image";
  if ((uint16_t)(b[12] | (b[13] << 8)) != ESP_CHIP_ID_ESP32S3) return "The flasher's file is for another chip";
  uint32_t magic;
  memcpy(&magic, b + UPD_DESC_OFF, 4);
  if (magic != ESP_APP_DESC_MAGIC_WORD) return "The flasher's file isn't an app image";
  return nullptr;
}

// ---------------------------------------------------------------- dates

static uint32_t epochOf(int y, int m, int d, int hh, int mi, int ss) {
  // days since 1970-01-01 (civil calendar)
  y -= m <= 2;
  const int era = y / 400;
  const unsigned yoe = (unsigned)(y - era * 400);
  const unsigned doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
  const unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
  const long days = era * 146097L + (long)doe - 719468L;
  return (uint32_t)(days * 86400L + hh * 3600L + mi * 60L + ss);
}

static int monthOf(const char* m) {
  static const char MON[] = "JanFebMarAprMayJunJulAugSepOctNovDec";
  for (int i = 0; i < 12; i++) if (strncmp(MON + i * 3, m, 3) == 0) return i + 1;
  return 0;
}

// "Fri, 11 Dec 2026 16:02:43 GMT" -> epoch, 0 if unreadable
static uint32_t httpDate(const char* s) {
  const char* c = strchr(s, ',');
  int d, y, hh, mi, ss;
  char mon[4] = "";
  if (!c || sscanf(c + 1, " %d %3s %d %d:%d:%d", &d, mon, &y, &hh, &mi, &ss) != 6) return 0;
  const int m = monthOf(mon);
  return m && y >= 2020 ? epochOf(y, m, d, hh, mi, ss) : 0;
}

// when this build was compiled (__DATE__ / __TIME__: UTC on the CI that builds
// the flasher, the builder's local time otherwise)
static uint32_t buildEpoch() {
  char mon[4] = "";
  int d, y, hh, mi, ss;
  if (sscanf(__DATE__, "%3s %d %d", mon, &d, &y) != 3) return 0;
  if (sscanf(__TIME__, "%d:%d:%d", &hh, &mi, &ss) != 3) return 0;
  const int m = monthOf(mon);
  return m ? epochOf(y, m, d, hh, mi, ss) : 0;
}

// ---------------------------------------------------------------- check

// the install in progress (see installStart)
static struct {
  InstState st;
  uint32_t  total, have, last_rx, restart_at, last_draw;
  const esp_partition_t* part;
  esp_ota_handle_t h;
  bool      ota_open;
  uint8_t*  buf;
  // version mark scanner (same rules as the browser update)
  uint8_t   tag_m, tag_st, ver_n;
  bool      tag_ok;
  char      ver[32];
  char      err[96];
} in;

static CheckState s_ck = CK_NONE;
static uint32_t   s_ck_at = 0;
static Remote     s_remote;
static char       s_ck_err[64];
static bool       s_new_seen = false;
static bool       s_rel_seen = false;   // ...and it was a higher release number

static const char* setErr(char* dst, size_t n, const char* msg) {
  snprintf(dst, n, "%s", msg);
  return dst;
}

// leading "x.y.z" of a version string ("1.2.0", "1.2.0-beta", "1.2.0_261231-phase3")
static bool verNum(const char* s, int v[3]) {
  v[0] = v[1] = v[2] = 0;
  if (!s || !isdigit((unsigned char)*s)) return false;
  for (int i = 0; i < 3; i++) {
    while (isdigit((unsigned char)*s)) v[i] = v[i] * 10 + (*s++ - '0');
    if (*s != '.' || !isdigit((unsigned char)s[1])) break;
    s++;
  }
  return true;
}

// 1 = a is a higher release than b, 0 same x.y.z, -1 lower, -2 can't tell
static int8_t verCmp(const char* a, const char* b) {
  int x[3], y[3];
  if (!verNum(a, x) || !verNum(b, y)) return -2;
  for (int i = 0; i < 3; i++)
    if (x[i] != y[i]) return x[i] > y[i] ? 1 : -1;
  return 0;
}

// "version" from the channel's manifest into out ("" if it can't be read)
static void manifestVersion(UITask& ui, Channel ch, char* out, size_t n) {
  out[0] = 0;
  char url[96];
  snprintf(url, sizeof(url), UPD_BASE "%s", ch == CH_BETA ? "manifest-beta.json" : "manifest.json");
  uint32_t ms = 0;
  s_http->end();
  if (httpGet(ui, url, 0, ms) != 200 || s_http->getSize() > 4096) return;
  char buf[640];
  size_t got = 0;
  WiFiClient* st = s_http->getStreamPtr();
  const uint32_t t0 = millis();
  while (st && got < sizeof(buf) - 1 && millis() - t0 < 5000) {
    int r = st->available() ? st->read((uint8_t*)buf + got, sizeof(buf) - 1 - got) : 0;
    if (r > 0) got += r;
    else if (!s_http->connected() && !st->available()) break;
    else delay(2);
  }
  buf[got] = 0;
  const char* k = strstr(buf, "\"version\"");
  if (!k) return;
  k = strchr(k + 9, ':');
  if (k) k = strchr(k, '"');
  if (!k) return;
  k++;
  size_t i = 0;
  while (k[i] && k[i] != '"' && i < n - 1 && isprint((unsigned char)k[i])) { out[i] = k[i]; i++; }
  out[i] = 0;
  if (k[i] != '"') out[0] = 0;        // cut short or odd: don't trust it
}

// Blocking (a TLS handshake and 288 bytes, a few seconds). nullptr = r filled.
static const char* doCheck(UITask& ui, Channel ch, Remote& r) {
  static char err[64];
  if (ui.wifiState() != 2) return "Connect WiFi first (Settings > WiFi connect)";
  if (const char* e = hostCheck(ui)) return e;
  uint8_t* head = (uint8_t*)heap_caps_malloc(UPD_HEAD, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
  if (!head || !netOpen()) { heap_caps_free(head); netClose(); return "Not enough memory"; }
  char url[96];
  snprintf(url, sizeof(url), UPD_BASE "%s", fileName(ch));
  uint32_t ms = 0;
  const int code = httpGet(ui, url, UPD_HEAD - 1, ms);
  const char* e = nullptr;
  memset(&r, 0, sizeof(r));
  r.chan = ch;
  r.rel = -2;
  if (code == 404) {
    e = ch == CH_BETA ? "No beta build on the flasher right now" : "No build on the flasher right now";
  } else if (code != 200 && code != 206) {
    e = setErr(err, sizeof(err), ui.mapHttpFail("update check", code, s_tls, ms));
  } else {
    // 206: "Content-Range: bytes 0-287/2234352"; a server that ignores Range: 200 + the whole size
    long total = s_http->getSize();
    if (code == 206) {
      const String range = s_http->header("Content-Range");
      const int slash = range.indexOf('/');
      total = slash >= 0 ? atol(range.c_str() + slash + 1) : 0;
    }
    if (total < UPD_MIN_SIZE) e = "The flasher's file is too small to be firmware";
    else if (!readFull(head, UPD_HEAD)) e = "Connection lost during the check";
    else e = headCheck(head);
    if (!e) {
      r.size = (uint32_t)total;
      memcpy(r.sha, head + UPD_SHA_OFF, sizeof(r.sha));
      r.published = httpDate(s_http->header("Last-Modified").c_str());
      const uint32_t built = buildEpoch();
      r.newer = 0;
      if (r.published && built) {
        if (r.published >= built) r.newer = 1;                       // published after this was compiled
        else if (r.published + 14 * 3600UL < built) r.newer = -1;    // older, whatever the builder's time zone
      }
      manifestVersion(ui, ch, r.ver, sizeof(r.ver));
      r.rel = r.ver[0] ? verCmp(r.ver, MESHDECK_VERSION) : -2;
    }
  }
  netClose();
  heap_caps_free(head);
  return e;
}

static bool sameAsThis(const Remote& r) {
  const esp_app_desc_t* d = esp_ota_get_app_description();
  return d && memcmp(d->app_elf_sha256, r.sha, sizeof(r.sha)) == 0;
}

void requestCheck() {
  if (in.st == IN_FAIL) { in.st = IN_IDLE; in.err[0] = 0; }   // an old error goes with a new check
  s_ck = CK_WAIT;
  s_ck_at = millis() + 150;            // let the screen show "Checking..." first
}

CheckState    checkState() { return s_ck; }
const Remote& remote()     { return s_remote; }
const char*   checkError() { return s_ck_err; }
bool          newBuildSeen() { return s_new_seen; }
bool          newReleaseSeen() { return s_rel_seen; }

static void logResult(UITask& ui, const Remote& r, bool same) {
  ui.termLog(C_TERM_SYS, "update: %s flasher %s build %02x%02x%02x%02x, %u bytes: %s", channelName(r.chan),
             r.ver[0] ? r.ver : "(no version)", r.sha[0], r.sha[1], r.sha[2], r.sha[3], (unsigned)r.size,
             same ? "this build" : r.rel > 0 ? "new release" : r.rel == -1 ? "older release"
             : r.newer > 0 ? "newer" : r.newer < 0 ? "older" : "different");
}

static void runCheck(UITask& ui) {
  Remote r;
  const char* e = doCheck(ui, channel(), r);
  if (e) {
    snprintf(s_ck_err, sizeof(s_ck_err), "%s", e);
    s_ck = CK_FAIL;
    ui.termLog(C_TERM_ERR, "update check: %s", e);
  } else {
    s_remote = r;
    const bool same = sameAsThis(r);
    s_ck = same ? CK_SAME : CK_NEW;
    if (!same) s_new_seen = true;
    if (!same && r.rel > 0) s_rel_seen = true;
    logResult(ui, r, same);
  }
  ui.requestDraw();
}

// ---------------------------------------------------------------- daily check

static uint32_t s_auto_next = 0;      // millis() of the next look at whether one is due
static uint32_t s_auto_done = 0;      // millis() of the last daily check this boot (0 = none)

static void dailyCheck(UITask& ui, uint32_t now) {
  if ((int32_t)(now - s_auto_next) < 0) return;
  s_auto_next = now + 60000;           // look again in a minute
  if (!cfg.daily || now < UPD_FIRST_MS) return;
  if (ui.wifiState() != 2 || now - ui.hw.lastActivityMillis() < UPD_IDLE_USER) return;
  if (ui.current() == SCR_UPDCHECK || ui.current() == SCR_UPDATE || ui.voiceBusy()) return;
  const uint32_t epoch = ui.epochNow();
  const bool clock_ok = epoch > CLOCK_VALID;
  if (clock_ok && cfg.last_auto && epoch >= cfg.last_auto && epoch - cfg.last_auto < UPD_DAY_S) return;
  if (s_auto_done && now - s_auto_done < UPD_DAY_MS) return;

  Remote r;
  const char* e = doCheck(ui, channel(), r);
  if (e) {
    ui.termLog(C_TERM_ERR, "daily update check: %s", e);
    s_auto_next = now + UPD_RETRY_MS;
    return;
  }
  s_auto_done = now ? now : 1;
  if (clock_ok) cfg.last_auto = epoch;
  const bool same = sameAsThis(r);
  logResult(ui, r, same);
  if (!same && r.rel != -1 && (r.rel > 0 || r.newer >= 0)) {
    s_new_seen = true;
    if (r.rel > 0) s_rel_seen = true;
    s_remote = r;
    // Only a new release pops up (once per build); a newer build of the same
    // release (main moves on between releases) just shows in Settings. If the
    // manifest couldn't be read (rel -2), fall back to telling about builds.
    if ((r.rel > 0 || r.rel == -2) && memcmp(cfg.seen, r.sha, sizeof(cfg.seen)) != 0) {
      memcpy(cfg.seen, r.sha, sizeof(cfg.seen));
      char t[64];
      if (r.rel > 0) snprintf(t, sizeof(t), "MeshDeck %s is out: Settings > Check for update", r.ver);
      else snprintf(t, sizeof(t), "New MeshDeck build: Settings > Check for update");
      ui.toast(t, C_CYAN);
    }
  }
  saveCfg();
}

// ---------------------------------------------------------------- install

static size_t tagPrefixLen() {
  const char* c = strchr(MD_FW_TAG, ':');
  return c ? (size_t)(c - MD_FW_TAG) + 1 : 0;
}

static bool verChar(uint8_t b) { return isalnum(b) || b == '.' || b == '_' || b == '-' || b == '+'; }

static void tagScan(const uint8_t* b, size_t n) {
  const size_t plen = tagPrefixLen();
  if (!plen) return;
  for (size_t i = 0; i < n && !in.tag_ok; i++) {
    const uint8_t c = b[i];
    if (in.tag_st == 0) {
      if (c == (uint8_t)MD_FW_TAG[in.tag_m]) {
        if (++in.tag_m == plen) { in.tag_st = 1; in.ver_n = 0; }
      } else in.tag_m = (c == (uint8_t)MD_FW_TAG[0]) ? 1 : 0;
    } else if (c == 0 && in.ver_n) {
      in.ver[in.ver_n] = 0;
      in.tag_ok = true;
    } else if (c && verChar(c) && in.ver_n + 1 < sizeof(in.ver)) {
      in.ver[in.ver_n++] = (char)c;
    } else {
      in.tag_st = 0;
      in.tag_m = (c == (uint8_t)MD_FW_TAG[0]) ? 1 : 0;
    }
  }
}

static void instRelease() {
  if (in.ota_open) { esp_ota_abort(in.h); in.ota_open = false; }
  netClose();
  if (in.buf) { heap_caps_free(in.buf); in.buf = nullptr; }
}

void installCancel(const char* why) {
  if (in.st != IN_RUN) return;
  instRelease();
  snprintf(in.err, sizeof(in.err), "%s", why ? why : "Stopped - nothing installed");
  in.st = IN_FAIL;
}

static void instFail(UITask& ui, const char* why) {
  installCancel(why);
  ui.termLog(C_TERM_ERR, "update: %s", why);
  ui.requestDraw();
}

static const char* startImpl(UITask& ui) {
  static char err[96];
  if (s_ck != CK_NEW) return "Check for an update first";
  if (ui.wifiState() != 2) return "Connect WiFi first (Settings > WiFi connect)";
  const int pct = Battery::percent();
  if (pct >= 0 && pct < 15 && !Battery::charging()) return "Battery low - charge it before updating";
  const Remote& r = s_remote;

  markGood();                          // using the UI to update: this build works (and
                                       // esp_ota_begin refuses while it is on trial)
  memset(&in, 0, sizeof(in));
  in.part = esp_ota_get_next_update_partition(nullptr);
  if (!in.part) return "No free app slot on this device";
  if (r.size > in.part->size) return "That build is too big for this device";
  in.buf = (uint8_t*)heap_caps_malloc(UPD_BUF, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
  if (!in.buf) return "Not enough memory";
  in.st = IN_RUN;                      // from here on, instRelease() / installCancel() clean up
  in.total = r.size;

  const char* e = hostCheck(ui);
  if (!e && !netOpen()) e = "Not enough memory";
  if (!e) {
    char url[96];
    snprintf(url, sizeof(url), UPD_BASE "%s", fileName(r.chan));
    uint32_t ms = 0;
    const int code = httpGet(ui, url, 0, ms);
    if (code != 200) e = setErr(err, sizeof(err), ui.mapHttpFail("update download", code, s_tls, ms));
    else if ((uint32_t)s_http->getSize() != r.size) e = "The flasher changed since the check - check again";
    else if (!readFull(in.buf, UPD_HEAD)) e = "Connection lost";
    else if ((e = headCheck(in.buf)) == nullptr && memcmp(in.buf + UPD_SHA_OFF, r.sha, sizeof(r.sha)) != 0)
      e = "The flasher changed since the check - check again";
  }
  if (!e) {
    const esp_err_t oe = esp_ota_begin(in.part, OTA_WITH_SEQUENTIAL_WRITES, &in.h);
    if (oe != ESP_OK) {
      snprintf(err, sizeof(err), "Can't open the app slot: %s", esp_err_to_name(oe));
      e = err;
    } else {
      in.ota_open = true;
    }
  }
  if (!e) {
    const esp_err_t we = esp_ota_write(in.h, in.buf, UPD_HEAD);
    if (we != ESP_OK) {
      snprintf(err, sizeof(err), "Write failed: %s", esp_err_to_name(we));
      e = err;
    }
  }
  if (e) {
    instRelease();
    memset(&in, 0, sizeof(in));
    ui.termLog(C_TERM_ERR, "update: %s", e);
    return e;
  }
  tagScan(in.buf, UPD_HEAD);
  in.have = UPD_HEAD;
  in.last_rx = millis();
  ui.termLog(C_TERM_SYS, "update: downloading the %s build (%u bytes) into %s", channelName(r.chan),
             (unsigned)r.size, in.part->label);
  return nullptr;
}

const char* installStart(UITask& ui) {
  if (in.st == IN_RUN || in.st == IN_DONE) return "Already installing";
  const char* e = startImpl(ui);
  if (e) {
    snprintf(in.err, sizeof(in.err), "%s", e);
    in.st = IN_FAIL;
  }
  return e;
}

static void instFinish(UITask& ui) {
  char err[96];
  if (!in.tag_ok) {
    instFail(ui, "No MeshDeck version mark in the download - nothing installed");
    return;
  }
  in.ota_open = false;
  esp_err_t e = esp_ota_end(in.h);     // ESP-IDF checks the whole image (checksum, SHA-256)
  if (e == ESP_OK) e = esp_ota_set_boot_partition(in.part);
  if (e != ESP_OK) {
    snprintf(err, sizeof(err), "%s: %s - nothing installed",
             e == ESP_ERR_OTA_VALIDATE_FAILED ? "The download is damaged" : "Install failed", esp_err_to_name(e));
    instFail(ui, err);
    return;
  }
  netClose();
  heap_caps_free(in.buf);
  in.buf = nullptr;
  in.st = IN_DONE;
  in.restart_at = millis() + UPD_RESTART_MS;
  if (!in.restart_at) in.restart_at = 1;
  ui.termLog(C_TERM_SYS, "update: installed %s into %s, restarting", in.ver, in.part->label);
  ui.requestDraw();
}

static void instPoll(UITask& ui, uint32_t now) {
  if (in.st == IN_DONE) {
    if ((int32_t)(now - in.restart_at) >= 0) ESP.restart();
    return;
  }
  if (in.st != IN_RUN) return;
  if (ui.wifiState() != 2) { instFail(ui, "WiFi lost - nothing installed"); return; }
  WiFiClient* st = s_http ? s_http->getStreamPtr() : nullptr;
  if (!st) { instFail(ui, "Connection lost - nothing installed"); return; }
  const uint32_t t0 = millis();
  while (in.have < in.total && millis() - t0 < UPD_SLICE_MS) {
    const int av = st->available();
    if (av <= 0) {
      if (!s_http->connected()) { instFail(ui, "Connection lost - nothing installed"); return; }
      break;
    }
    size_t want = (size_t)av;
    if (want > UPD_BUF) want = UPD_BUF;
    if (want > in.total - in.have) want = in.total - in.have;
    const int r = st->read(in.buf, want);
    if (r <= 0) break;
    const esp_err_t e = esp_ota_write(in.h, in.buf, (size_t)r);
    if (e != ESP_OK) {
      char m[80];
      snprintf(m, sizeof(m), "Write failed: %s - nothing installed", esp_err_to_name(e));
      instFail(ui, m);
      return;
    }
    tagScan(in.buf, (size_t)r);
    in.have += (uint32_t)r;
    in.last_rx = millis();
  }
  ui.hw.kickActivity();                // in use: don't sleep under it
  if (in.have >= in.total) { instFinish(ui); return; }
  if (millis() - in.last_rx > UPD_IDLE_MS) { instFail(ui, "The server stopped sending - nothing installed"); return; }
  if (now - in.last_draw > 300) { in.last_draw = now; ui.requestDraw(); }
}

InstState   installState()   { return in.st; }
uint32_t    installHave()    { return in.have; }
uint32_t    installTotal()   { return in.total; }
const char* installVersion() { return in.tag_ok ? in.ver : ""; }
const char* installError()   { return in.err; }

// ---------------------------------------------------------------- hooks

void begin(UITask& ui) {
  loadCfg();
  s_begin_ms = millis();
  const esp_partition_t* run = esp_ota_get_running_partition();
  esp_ota_img_states_t st;
  s_pending = run && esp_ota_get_state_partition(run, &st) == ESP_OK && st == ESP_OTA_IMG_PENDING_VERIFY;
  s_ui_up = true;
  if (esp_register_shutdown_handler(onRestart) != ESP_OK)
    ui.termLog(C_TERM_ERR, "update: no restart hook - a reboot in the first %u s goes back",
               (unsigned)(UPD_CONFIRM_MS / 1000));
  if (s_pending)
    ui.termLog(C_TERM_SYS, "update: new build on trial in %s - kept after %u s", run->label,
               (unsigned)(UPD_CONFIRM_MS / 1000));

  // went back from a build that didn't start? (any update path) Say so once.
  const esp_partition_t* bad = esp_ota_get_last_invalid_partition();
  if (bad && !cfg.rb_noted) {
    s_rb_notice = true;
    cfg.rb_noted = 1;
    saveCfg();
    ui.termLog(C_TERM_ERR, "update: the build in %s didn't start - went back to this one (%s)", bad->label,
               run ? run->label : "?");
  } else if (!bad && cfg.rb_noted) {
    cfg.rb_noted = 0;
    saveCfg();
  }
}

void loop(UITask& ui) {
  const uint32_t now = millis();
  // kept after UPD_CONFIRM_MS, or at once when Update firmware is opened: an
  // update installed from a build still on trial would leave it pending
  // behind the new one, and the bootloader would give up on both
  if (s_pending && (now - s_begin_ms >= UPD_CONFIRM_MS || ui.current() == SCR_UPDATE)) {
    markGood();
    if (!s_pending) {
      ui.termLog(C_TERM_SYS, "update: new build confirmed, rollback cancelled");
      ui.toast("Firmware update OK", C_GREEN);
    }
  }
  if (s_rb_notice && now - s_begin_ms > 4000) {
    s_rb_notice = false;
    ui.toast("New firmware didn't start - back to the old one", C_YELLOW);
  }

  instPoll(ui, now);
  if (s_ck == CK_WAIT && (int32_t)(now - s_ck_at) >= 0) {
    if (ui.current() == SCR_UPDCHECK) runCheck(ui);
    else s_ck = CK_NONE;               // left before it ran
  }
  if (in.st != IN_RUN) dailyCheck(ui, now);
}

}  // namespace UpdCheck

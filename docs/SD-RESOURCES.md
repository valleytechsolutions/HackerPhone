# HackerPhone SD resources

The [SD starter pack](https://valleytech-hackerphone.pages.dev/resources/hackerphone-sd.zip)
contains the supported folder layout and an optional vendor database. Merge the
`hackerphone` folder into your existing card. Keep existing files; no format is needed.
The owner's 64 GB card has already mounted successfully on this sample.

| SD path | Used for |
| --- | --- |
| `/hackerphone/wallpapers/*.hpw` | Home wallpaper, selected in Settings → Wallpaper |
| `/hackerphone/messages/history.jsonl` | Private SMS history, created by the phone |
| `/hackerphone/messages/mms-*.mms` | Private complete MMS envelopes retained for decoding / recovery |
| `/hackerphone/messages/push-*.bin` | Private binary SMS / MMS notifications; not downloaded photos |
| `/hackerphone/photos/` | Private JPEG/PNG files saved by the experimental MMS downloader, or copied by the owner |
| `/hackerphone/oui.bin` | Optional IEEE MA-L vendor allocation lookup |
| `/hackerphone/oui.json` | Database format, source and SHA-256 provenance |
| `/hackerphone/music/` | User-provided MP3 files |
| `/hackerphone/tones/` | User-provided `call.rtttl`, `sms.rtttl`, `recon.rtttl`, `tool.rtttl` |
| `/hackerphone/ir/` | User-provided or learned Flipper-format `.ir` files |
| `/hackerphone/ssids.txt` | One lab SSID per line; original examples included |

## Wallpapers

Use the [wallpaper tab](https://valleytech-hackerphone.pages.dev/customize.html)
to crop a PNG, JPEG or WebP and download or transfer it over USB. Conversion happens
locally. Install HackerPhone 0.8 first and leave the normal phone application running.
USB transfer creates a new filename, checks the complete file CRC, then selects it.
Existing images are never overwritten. A failed transfer cannot change the selection.
The installer and wallpaper uploader must not hold the same serial port simultaneously.

The format is `HPW1`: 16-byte header (magic, little-endian uint16 width=160,
height=86, uint32 payload length=27520, uint32 CRC32), then big-endian RGB565 pixels.
The phone validates dimensions, length and CRC before allocating the cached image.
Up to 24 wallpaper files are listed. Matrix rain and theme-logo choices need no SD.
The home menu remains visible on the left, so preview the crop before transferring.

Baseline JPEGs already on SD can also be converted by **SD files → file actions →
Use JPEG as wallpaper** (up to 1 MB and 4096 × 4096, subject to the 384 KB scaled decode buffer). Original photos are kept.
See [0.8 controls](PHONE-08.md) for the experimental MMS receiver and its limits.

## Vendor database and credits

The snapshot comes from the IEEE MA-L registry mirrored in
[JimGat's CYM SD Assets](https://github.com/JimGat/CYM-SD-Assets), pinned at
`d4c93f3478b92e36bc3cca3e02be14cadc4f2698`. Source URL and hashes are in the pack.
IEEE assignment facts and organization names retain their source attribution;
HackerPhone's MIT license does not grant trademark rights or relicense source data.
CYM's SD provisioning is a workflow reference. Its `OUI1` binary is not compatible
with HackerPhone's independently defined `HPOUI1` format and is not copied as firmware.

To refresh, obtain the [IEEE MA-L CSV](https://standards-oui.ieee.org/oui/oui.csv), then:

```text
python tools/build_vendor_db.py oui.csv hackerphone/oui.bin
```

Copy the resulting `oui.bin` and `oui.json` to `/hackerphone/` and restart the phone.
The lookup excludes randomized/private addresses. An OUI names an allocation holder;
it does not prove the product model, operator, intent, or presence of a camera.

The owner's DragonDetector parser and identifiers are already compiled into the
firmware, with the original notices in `third_party/dragon` and `CREDITS.md`.
They do not require a second database on SD. NFC/RFID dictionaries and BlueDuck
scripts from CYM are not bundled because this phone has no corresponding implemented
hardware or script interpreter. Unsupported files would not add those capabilities.

## Private data

Message history, binary notifications, recordings, radio captures, credentials and
recovery images belong on your private card/backups. They are not included in the
starter pack or public source archive. The phone does not delete SIM messages while
importing them. The chat archive is capped at 2 MB, with the latest 128 records visible.
Back up and move the archive manually before it fills; the firmware never silently
deletes old messages. Multipart SMS currently appears as numbered parts.

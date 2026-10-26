# HackerPhone 0.8 — messages, wallpapers and familiar security menus

The existing nine-item home layout stays in place. New installations default to
the Matrix theme and animated rain behind the Valleytech logo. Existing color
theme preferences are preserved. Signal bars show coarse modem RSSI; the second
line now says `LTE connected`, with a radio activity label only when a tool is active.
It no longer says `IDLE` while the phone is available for calls.

The current [0.9 messaging and calling guide](PHONE-09.md) supersedes the
message-storage and draft limits described below.

## Messaging

In 0.8.1, **Messages** lists **New message**, conversations, the saved draft, and
**Check new messages**, in that order. Use Up/Down and A to select; B goes back.
New message opens a contact picker with an option to enter a number. Open a
conversation to read messages or write a reply. Photo entries say `[Photo message]`.
Back retains the message and conversation you were reading.
In the composer, 2–9 use multi-tap letters, 0 inserts a space, 1 offers punctuation,
`#` changes case, `*` commits the current letter, Left/Right moves the cursor,
B erases, D returns to the chat with the draft retained, and A reviews the send.
Draft text and recipient persist after two seconds without another edit.

Ordinary ASCII is packed into one GSM-7 SMS (up to 160 septets; extended symbols
use two). Other supported BMP text uses one UCS-2 SMS, up to 70 characters.
There is no silent splitting, truncation or automatic resend. `Sent to carrier`
means modem acceptance, not proof the recipient read or received it. A power loss
or timeout during sending leaves an unknown result that must be checked manually.

The inbox imports SMS-DELIVER records from SIM and modem storage, with GSM-7,
extension characters, UCS-2/UTF-16 receipt and bounded UDH parsing. It preserves
timestamps and numbered multipart segments. SIM messages are never deleted by
import. Chat history is private on SD; the latest 128 records are displayed and
the archive stops growing at 2 MB. Without SD, chats remain in RAM. A saved draft
still lives in NVS. Calls take priority over further inbox work.

## Wallpapers and photos

**Settings → Theme** selects both the colors and home logo. In 0.8.2, the logo
follows the theme over Matrix rain as well as on the plain logo background:
Valleytech for VTS Red/Matrix, Biscuit Shop for Biscuit Shop, Marauder for Marauder,
and BWM for Dragon/Green Radar/Black & Gold. An explicitly selected SD wallpaper
remains a separate choice.

**Settings → Wallpaper** offers Matrix + theme logo, Theme logo, and up to
24 `.hpw` images on SD. The [wallpaper page](https://valleytech-hackerphone.pages.dev/customize.html)
converts PNG/JPEG/WebP locally, previews the crop and sends a new file over USB.
It uses the running application, not flash mode. Full-file CRC and atomic rename
must succeed before an image becomes selectable. No existing file is overwritten.

For baseline JPEG files already on SD, open **SD files → file actions → Use JPEG
as wallpaper**. On-device conversion supports files up to 1 MB and 4096 × 4096, subject to the 384 KB scaled decode buffer;
progressive JPEG, GIF and PNG need conversion on the wallpaper page. The photo is
center-cropped to the 160 × 86 home background, and the left menu remains opaque.
Original photos are preserved. Open a JPEG or PNG in SD files to view it; press B
to return. After downloading an MMS, select **View photo** with A in the message.
Choose **Reply** below it to write a response. PNG viewing supports non-interlaced images with up to 8 bits per channel,
4096 × 4096 pixels and a 1 MB compressed file. PNG CRCs are checked, and only a
preview plus one row are expanded in memory. The viewer fits the whole image;
wallpaper conversion remains a separate action that center-crops it.

## Experimental Mint MMS

Quectel's EG9x MMS AT API does not receive photo messages on behalf of the app.
HackerPhone implements a bounded WAP Push notification and OMA multipart reader.
At startup it queries `AT+QCFG="mms_rec_control"`; if MMS pushes are being discarded,
it enables retention. This setting is persistent and is written only when needed.

When a recognized picture notification arrives, open it, select **Download photo**
and press A to download over Mint LTE. The client accepts only the exact supported Mint/T-Mobile MMSC hostnames,
does not follow redirects, limits a complete message to 1 MB, and saves up to eight
JPEG/PNG attachments under `/hackerphone/photos/`. The saved extension follows the
actual image signature when carrier MIME metadata is wrong. A complete raw MMS is
retained privately under `/hackerphone/messages/`. Incoming calls cancel a download.
Downloads request 256 KB ranges and verify Content-Range offsets and totals;
a server that ignores ranges is accepted only for an initial complete response.
Transfers are bounded to eight requests and four minutes. While downloading,
select **Cancel download** with A to cancel. B returns to the conversation while
the transfer continues. After success, select **View photo** with A. The previous
Right-to-view and *-to-download shortcuts still work. Downloading or viewing a photo never
changes the wallpaper; customization remains a separate Settings / SD-file action. Cellular data may remain on;
it can be stopped in Settings → Cellular. No cloud relay or image upload is involved.

Carrier interoperability, notification acknowledgement and repeat-download
behavior still need validation. RCS, iMessage, group chat, MMS sending, video,
audio attachments and animated image viewing are not implemented. An SMS or MMS
notification is not proof a photo was downloaded; check the actual saved attachment.
See [validation](VALIDATION.md) for measured results and remaining checks.

## Security navigation

Names and relative order reference [Marauder v1.19.2](https://github.com/justcallmekoko/ESP32Marauder/releases/tag/v1.19.2):
WiFi → Sniffers, Scanners, Attacks, General; Bluetooth → Sniffers, Bluetooth Attacks.
Back is the first selection in submenus. The physical keypad replaces touchscreen
navigation; the phone's existing layout is retained.

**Bluetooth → Bluetooth Attacks → FindMy Sound → Beep all** runs the existing
15-second sound-request sweep, attempting at most eight fresh Find My/DULT tracker
addresses. **Beep selected** opens the per-device action. Devices may reject a
request, and a GATT write does not prove an audible beep. No broad sweep was run
against nearby devices during testing.

The General and scan entries open the matching HackerPhone editor, target or review
screen. Modes without an implementation open an explicit explanation, including
Karma, MAC Monitor, selection of probe SSIDs/portal HTML, and multiple saved Wi-Fi
profile management. Existing targeted/flood labels share the bounded target/list
configuration. This is familiar navigation, not complete Marauder functional parity.
Hardware remains 2.4 GHz Wi-Fi and BLE; no 5 GHz or Bluetooth Classic support is claimed.

The [SD resource pack](SD-RESOURCES.md) includes the optional converted vendor
registry. Detector family matching and DragonDetector data are already in firmware.

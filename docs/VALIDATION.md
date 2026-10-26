# Engineering validation

## 2026-10-25 — 0.9 conversations, drafts and recent calls

- Native checks pass for the 1,024-entry metadata index, per-contact drafts,
  1,688 interrupted draft writes, checksum failure/recovery, call classification,
  capacity limits, clock rollover and word-wrapped message paging. The actual
  SD service is compiled against the pinned ArduinoJson headers with in-memory
  file adapters: 1,201 records, legacy JSONL, incomplete/malformed rows, lazy
  message reads, read-state persistence, write failure and missing-SD startup.
  The existing 42 core groups and band malformed-input suite also pass.
- On the connected MP24, all eight pre-existing messages loaded, and the private
  SD archive remained byte-identical after the upgrade. Two synthetic drafts
  survived application restart and reopening their recipient numbers; their
  displayed text was compared with the pre-restart framebuffer. Only those
  temporary drafts were erased afterward. No SMS was sent by this UI test.
- Existing saved photo viewing, message options, Back to the same conversation,
  the Phone menu, empty Recent calls navigation and Contacts returning to the
  originating Phone/Dial screen passed on hardware. Themes/photos were retained.
- Final hardware checks: LTE registered, no modem timeouts, no display errors,
  heap integrity passed and 8,248 bytes of loop-stack headroom. Voice transport
  and modem configuration are unchanged. A subsequent real incoming SMS was
  saved to SD, displayed with an unread count, opened correctly and marked read
  in the persistent SD journal. Heap integrity still passed after about two
  hours of uptime, with 5,060 bytes of minimum loop-stack headroom. The owner
  confirmed only a text was sent; live missed-call acceptance remains pending.
  This is not a new two-way-audio or long-duration reliability certification.
- Application-only installation at 0x10000 verified by the flash tool. The
  bootloader/partition layout was retained; original recovery and current
  message/NVS backups were saved privately. Final size: **1,991,280 bytes**;
  SHA-256: `27c13207a9effdd4aaf621278287f855427b8b199fe188ff01c432b06ee06aed`.

## 2026-10-24 — 0.8.2 theme logos on Matrix rain

- All seven themes were checked on the connected phone with both Matrix rain
  and the plain logo background. Visible logo pixels matched the existing
  theme-specific assets; Biscuit Shop and Marauder were visually inspected.
  The owner's selected Marauder theme and Matrix background were restored.
- The application uses one logo selector for both backgrounds, retains the
  supplied artwork/colors and leaves custom SD wallpapers separately selectable.
  Heap integrity passed with 9,404 bytes of loop-stack headroom; LTE remained
  registered with no modem command timeouts.
- Application-only flash verified: **1,973,248 bytes**, SHA-256
  `4e65d7b92ffa6ae1f58f0c0dbcc1042daa3be13f83cdc6bdca57f7a082d67cd9`.


## 2026-10-24 — 0.8.1 message and photo usability

- On-device navigation checks cover visible View photo / Reply selections, A to open
  the photo, B back to the same message and conversation, the new contact picker,
  and both reply/contact selection opening the composer. No SMS was sent by
  these UI checks. Conversations appear above draft and inbox-refresh controls.
- A real photo-transfer start exercised the connecting/progress screen and its
  visible Cancel download action. A cancelled the worker; data shutdown restored
  115,200 baud and LTE registration. The previously saved image was preserved.
  Framebuffer inspection confirmed readable action rows and progress spacing.
- The final app reports zero I2C/display errors, a passing heap check and 9,404
  bytes of loop-stack headroom. Application-only flashing passed hash verification.
  Size: **1,985,584 bytes**; SHA-256:
  `0d3dbf91ec8fe614f58fe07e98cf49224a323d9ed24f083480156b1dce3f9170`.


## 2026-10-24 — 0.8 chats, photos and customization

- Forty-two native test groups pass, including GSM-7/UCS-2 inbox decoding,
  concatenation headers, binary WAP notifications, MIME/OMA multipart bounds,
  strict carrier hostnames, HTTP range bounds, and wallpaper CRC validation.
  SMS and MMS parsers each received 20,000 malformed inputs; the existing
  40,000-input radio and band sweeps also pass. These do not establish carrier
  interoperability or field detection accuracy.
- Real incoming SMS was imported from SIM/modem stores and saved to private SD
  history. Previously imported records survived a hardware restart without
  duplication. The current preview displays the latest 128 records and keeps
  numbered multipart segments separate. A real outgoing SMS and long-duration
  inbox reliability still need acceptance.
- The connected sample displayed the Matrix/VTS home, corrected LTE status,
  security categories and FindMyBeep controls. No active attack or broad tracker
  sweep was run. Menu familiarity is not complete Marauder functionality.
- Browser image conversion, desktop/mobile layout, chooser cancellation and the
  complete synthetic-loader installation flow passed. Thirty browser-unit tests
  cover installer checks and wallpaper uploads. A real 27,536-byte wallpaper
  transferred over USB with CRC verification and was applied. Known-color
  pixels exposed and then verified the RGB565 byte-order correction.
- An owner-logo JPEG was uploaded, decoded and viewed on the actual phone. The
  photo viewer fits the full image and has Back/Home controls. Viewing and
  downloading do not change wallpaper; the message/viewer wallpaper shortcut was
  removed after owner feedback. The overlapping SMS/download status labels were
  replaced by a dedicated, visually checked photo-download screen.
- The owner's MMS resend produced a real WAP notification from `mtc.t-mobile.com`.
  The parser now recognizes that exact host and extracts the original sender
  into the correct contact conversation. This modem rejects the optional
  `mms_rec_control` query; no retention setting was changed on this sample.
  Early 115,200-baud transfers ended incomplete; this server ignored range
  requests. At 230,400 baud, the final sample downloaded the complete 946,628-byte
  MMS and saved its 946,165-byte PNG in about 50 seconds. The carrier mislabeled
  that PNG as JPEG; a synthetic regression test now covers signature-based
  extension selection. The actual 1445 × 1089 image opened on the phone, and all
  9,804 sampled preview pixels matched the original. Matrix wallpaper remained
  selected. Heap integrity passed with 8,844 bytes of loop-stack headroom.
  Stopping data restored 115,200 baud and online/SIM-ready/LTE registration, with
  zero command timeouts. A warm-restart recovery now checks both known UART rates
  before the single startup power-key pulse. One successful photo is not
  comprehensive carrier interoperability; acknowledgement and long-term receipt
  remain unfinished.
- The public SD pack is generated from the pinned public IEEE CSV mirror, with
  40,201 converted allocation records and SHA-256 provenance. It is built from an
  explicit public staging list, never from the owner's card or recovery folder.
- The 2,090,468-byte vendor database uploaded with matching CRC32 `05e511eb`;
  after restart the device loaded all 40,201 records. USB upload chunks are now
  coalesced into 4 KB SD writes. A deliberately incorrect CRC was rejected and
  left no committed file. The final restart retained LTE registration, the saved
  photo opened with Right from its conversation, Matrix stayed selected, and
  display errors remained zero.
- Final 0.8 application: **1,983,856 bytes**, SHA-256
  `faf9e0c37305fbfb7cb8714ffbb5227d640f148e68cc0deede5d1b44d76266b2`.
- Each development update checked the connected S3 and original private recovery
  image, wrote only the app at 0x10000, and passed esptool hash verification.
  Bootloader, partitions and SD formatting were not changed. Two-way speech was
  owner-confirmed on 0.7; no new 0.8 listening acceptance is claimed here.

## Completed on the original device

- ROM identification: ESP32-S3 rev 0.2, 4 MB flash, 2 MB quad PSRAM.
- Full 4,194,304-byte recovery image, checksum recorded privately.
- Original app descriptor, partition table, boot diagnostics and peripheral identities inspected.
- Original firmware mounts the installed 3840 MB card and communicates with the EG91-NAX modem; SIM is absent.
- Recovery drill: original application partition restored, flash hash verified, and original runtime/AT diagnostics observed afterward. Other flash partitions and SD data were not written by that recovery.

## Native code checks

`tools/test_core.py` passes 28 groups covering normal no-SIM operation without power cycling, call state acknowledgments versus actual active calls, incoming call events, UCS-2 SMS PDU structure, bounded UTF-8 parsing, timeout/ambiguous message handling without auto-retry, SIM removal during a send, registration/CSQ status, wraparound timing, malformed UART lines, UART write failure, CSV quoting/formula neutralization, file path validation, PCAP record headers, bounded recon-table eviction, selected and detail-page target retention, vendor database bounds and private-address handling, disconnect/BLE burst monitors, lab/attack frame construction, and bounded IR import/protocol encoding.

The same run feeds 40,000 synthetic malformed/random radio buffers through the Wi-Fi/BLE parsers. These are robustness tests, not a field detection accuracy measurement.

## Startup diagnosis and display repair

Two early builds wrote successfully but left the screen blank. Restoring the original application recovered normal factory operation. The MP24 recipe now pins pioarduino `55.03.312-1` / Arduino 3.3.12 in a project-local toolchain.

Minimal USB-only and USB-plus-2-MB-PSRAM probes both booted under the existing bootloader. Added startup tracing localized the full application's stall to `TFT_eSPI::init()`, rather than establishing a bootloader mismatch. The application now uses a small ST7735 adapter through Espressif's queued SPI API; TFT_eSPI supplies only the framebuffer drawing operations. The adapter uses a 2,560-byte internal DMA staging buffer, bounded completion waits and a persistent transaction descriptor. A failed transfer stops further panel transfers while USB diagnostics remain available.

The replacement app subsequently reached `HP_READY`, mounted SD, communicated with the EG91 and identified SIM absence. Its framebuffer was captured and visually inspected. USB observed hundreds of completed display frames with zero SPI errors; that does not itself verify physical panel color, orientation or keypad usability. The dedicated SD write/read/compare test passed and removed its own temporary file. Existing card data was not formatted.

Recon testing also found a Bluetooth-controller initialization panic. Arduino 3.3.12's startup releases BLE memory unless a linked library registers that it needs it; pinned NimBLE-Arduino 2.3.6 does not include the new registration header. The radio adapter now includes the framework's `esp32-hal-alloc-ble-mem.h`, and initializes the default network event loop before Wi-Fi. Combined radio validation is recorded separately below.

## Combined radio validation

After the BLE memory registration fix, an on-device combined scan observed 456 Wi-Fi frames and 2,090 BLE advertisements. Queue drops remained zero; four successive ten-second samples each reported 138,192 bytes free internal heap and 1,956,348 bytes free PSRAM. Modem status stayed online/No-SIM, I²C errors stayed zero, and the display completed 1,080 cumulative frames with zero transfer errors. These observations establish a short engineering smoke test, not long-term field stability or detection accuracy. The final preview is rechecked after cleanup changes.

The earlier 0.1 preview SHA-256 was `95d157ff64e52523302600bc1ba6f0b6657bc242bb068950e118e6fe94fac0da` (1,238,976 application bytes). At 91.6 seconds uptime, its smoke test reported 440 Wi-Fi frames, 2,130 BLE advertisements, 42 live observations, zero queue drops, zero I²C errors, 906 completed display frames with zero transfer errors, 33,474 bytes in the SD CSV session, and a passing full heap integrity check. Free internal heap held at 138,120 bytes across the four radio samples; free PSRAM held at 1,956,348 bytes. The loop-task stack high-water mark was 5,048 bytes free. The modem remained online with SIM absent. The user subsequently confirmed the visible panel and joystick/A navigation.

## 0.2 toolkit validation — 2026-10-14

- Three successive ten-second combined listening samples held internal free heap at 112,632 bytes and free PSRAM at 1,930,748 bytes. At about 76 seconds uptime: 298 Wi-Fi frames, 1,380 BLE advertisements, zero queue drops, zero I²C errors and a passing heap-integrity check. Display transfers remained error-free.
- SD write/read/compare passed. A capture was exported in full over USB and independently parsed: 249 PCAP records, 87,052 total bytes, largest frame 561 bytes and no truncated records in that sample. This validates one short recording and export, not full-card or removal behavior.
- A temporary service on the owner's laptop verified GATT discovery (35 characteristics), an exact expected read, an acknowledged write received by the laptop, subscribe/notification delivery, unsubscribe and disconnect. Combined recon resumed afterward with zero queue drops and a passing heap-integrity check. The fixture was stopped after testing; no third-party device was connected.
- The laptop received the phone's named BLE test beacon. A requested Wi-Fi scan also independently observed its `HackerPhone-Lab` Wi-Fi beacon. Both timed modes were checked for the 15-second automatic stop; an explicit stop was also exercised. Successful driver calls alone were not treated as evidence of reception.
- Framebuffer inspection caught a partial-clear issue caused by using a display-sized clear on a landscape sprite. Full sprite clearing replaced it. The final preview's four themes, settings, security menu and SD browser were captured; inspection confirmed the old right-edge wallpaper artifact was gone. Screenshots verify the framebuffer, not the physical panel's contrast.
- PCAPs, nearby device identifiers, serial logs and recovery images remain local and are excluded from this repository.

The final 0.2 development preview was rebuilt from the separate HackerPhone folder and flashed application-only with a matching write hash: **1,304,784 bytes**, SHA-256 `cf099a1755aee5e8223fc2c5b10ef29898c7eb0e57a13c5a368632e7fb1d8dc9`. The final idle/UI check reported a passing heap-integrity check, 3,260 bytes of loop-task stack headroom, 296 display frames with zero transfer errors, working SD availability, and modem online/No-SIM. An empty GATT target command was rejected. This hash identifies the local tested artifact; rebuilding in another environment can change it.

## 0.3 attack and infrared preview — 2026-10-14

- All 21 local attack builders were exercised across 256 synthetic entropy values, including undersized output buffers, canaries, invalid targets and BLE advertisement structure. This checks construction/bounds, not peer vulnerability or delivery.
- A one-second, one-packet open-authentication session targeted the owner's explicitly selected test SSID. The driver accepted one request, reported no error, and the timer stopped the session. The accompanying capture contained two records and no authentication response. No deauthentication or pairing-spam effect is claimed from that pilot.
- IR native checks cover raw/parsed records, multiple buttons, malformed headers/names/values, the 1,024-duration limit, parsing-budget exhaustion, unsupported-protocol continuation, traversal rejection and spaced paths. NEC timing was decoded independently in the test to check address/command byte order and inverse bytes.
- On the final device build, the dedicated IR SD test passed: write two synthetic buttons, load/advance/backtrack, preserve the last button at end of file, then remove only the test fixture. Three receive start/stop cycles and a separate ten-second timeout completed without a reset. No optical signal was received during these unattended checks, and no IR transmission was performed.
- After two ten-second combined recon samples, internal free heap held at 111,492 bytes; the second sample had 156 Wi-Fi frames, 737 BLE advertisements, zero queue drops and zero I²C errors. Stopping recon, starting/stopping IR and rerunning its SD test left heap integrity passing with 2,696 bytes of loop-task stack headroom. Display transfers reached 802 frames with zero errors; the backlight probe succeeded.
- A preceding warm-reset boot had one backlight-expander probe failure. Initialization now retries that identified device up to three times, preserving unrelated output bits. The final boot reported no I²C error. USB framebuffer writes now check for a short write and allow bounded backpressure; final captures completed with their expected trailer.

Final locally flashed 0.3 application: **1,333,248 bytes**, SHA-256 `7789905e16505695a3cad50d9e6709a79854f34813075ff416cd35a8c963bdfb`. It was written only at `0x10000`, with recovery/identity checks and write-hash verification. A final startup fix explicitly holds the inverted IR emitter off before a capture. Its repeated IR SD/start-stop/timeout check passed, with zero I²C errors, 270 error-free display transfers, working backlight initialization and heap integrity passing. A private recovery copy of this working application is retained. The owner subsequently confirmed the Infrared menu and remote capture worked. Optical transmission, carrier measurement and appliance replay remain unverified.

## 0.4 recon and network preview — 2026-10-14

- Native tests pass **25 groups**, including 40,000 malformed/random radio buffers. New checks cover complete beacon/security-IE cloning, AP metadata, bounded SAE-token parsing, IPv4/subnet/DNS/HTTP parsing, saved-list encoding, Meta heuristics, AP address capture filters and ordered EAPOL exchanges. These tests do not establish RF attack effects.
- AP/channel verification found that a strong adjacent-channel beacon had been assigned the receiver's tuned channel. The advertised DS channel now takes precedence. USB channel changes were separately corrected to retune the radio rather than only update its logical variable; actual/logical channel diagnostics matched afterward.
- A private 20-second channel-focused capture recorded **3,443 frames with zero drops**. Neither supplied iPhone address was associated with the visible 2.4 GHz test AP in the captures, even after the owner browsed on Wi-Fi. **No targeted iPhone disconnect test was run**, and no reconnect/handshake success is claimed.
- Loading a saved list during a scan exposed queued pre-stop packets being applied after loading. Receive work now carries a scan generation, and stop invalidates/drains old work. A **44-entry** round trip then reloaded entirely stale; an invalid traversal path was rejected without changing the list. SD write/read and saved SSID-list tests passed.
- Owned laptop GATT fixtures independently received the exact **AirTag AF**, **Find My 01 00 03**, and **DULT 00 03** writes. Each request disconnected and cleared its busy state. This validates protocol delivery to the fixture, not real tracker audibility or ownership restrictions. No broad live sound sweep or pairing-spam effect test was performed.
- On-device TCP-open/TCP-closed/ICMP loopback tests passed. The actual AP interface came up at `192.168.4.1`. Local portal socket tests passed HTTP GET, a fragmented POST and DNS A response. The marked POST body was exported from SD and matched byte-for-byte; counters showed **1 form, 1 saved, 0 lost**. The initial self-test's AP-address connection was replaced with bounded loopback connections. These are local service tests, not a wireless client's portal/join validation.
- A selected-AP PCAP exported **72 records / 29,554 bytes**, with zero capture drops/errors. An independent parser checked that every frame contained that selected AP address. Passive/active BLE scan switching also completed.
- Final portal/capture check: **84,264 bytes internal heap**, **1,829,240 bytes PSRAM**, **2,696 bytes loop-task stack headroom**, passing heap integrity, zero I²C errors, **303 display transfers with zero errors**, working SD/backlight and modem online/No-SIM. This is a short engineering check, not long-duration stability certification.
- Framebuffers of scanners, lists, network tools, attacks and settings were visually reviewed. The owner confirmed that **Dedicated scanners, Saved device / SSID lists and Connected network tools scroll/open normally using the joystick and A/B/C**.

Locally flashed application: **1,468,000 bytes**, SHA-256 `b11612833ce314476328d7495a7650a9456beaf9889131c344a909bd4e47589a`. The flash operation verified device/recovery identity and wrote only the application at `0x10000`; its write hash matched. A private recovery copy of this artifact is retained. Captures, target identifiers, test logs and recovery binaries remain excluded from Git.

## Acceptance gates still open

1. The user confirmed the replacement panel is visible and joystick/A navigation works. The owner also confirmed the three expanded 0.4 menu groups; other individual workflows still need acceptance.
2. Sustained recording, removal/full-card behavior and power-loss recovery beyond the passing SD smoke test.
3. Long-duration No-SIM and registered-cellular operation while passive Wi-Fi/BLE scans run.
4. Field checks of device-family evidence and RSSI hunt behavior, plus sustained table/queue pressure tests.
5. Speaker/mic/PCM audio route and cellular call states work with a compatible SIM and carrier.
6. SMS inbox/outbox, actual sending/receiving, contacts and failure/retry UI are tested.
7. Each Marauder feature in the inventory is ported or has a specific hardware limitation recorded.
8. Daily power use and complete recovery/distribution checks remain required for a daily-use release. The owner-requested web installer now distributes an explicitly limited engineering preview; see the 2026-10-18 distribution record and `WEB-FLASHER.md` for its checks and untested paths.
9. Optical IR replay, carrier/polarity verification, range and imported-remote appliance behavior; reception was owner-confirmed.


## 0.5 audio, controls and SD workflows — 2026-10-14

- The owner confirmed headphone test audio, physical side volume controls, all
  eight LEDs, and the text/call/other tone previews. The default retro RTTTL
  sequences were retained after this feedback. Vibration was reported only while
  sound played; no independent vibration-motor control has been identified.
- Native checks pass 28 groups, adding power-button debounce/hold/wraparound,
  LED levels/masks, strict RTTTL parsing and malformed notes, MP3 ID3 bounds,
  SD paths and streaming CRC32. The existing 40,000 malformed/random radio
  parser checks continue to pass.
- A new original eight-second, 44.1 kHz stereo MP3 fixture was uploaded with
  CRC32 and exported in full with matching SHA-256. During combined radio
  scanning it decoded 308 frames / 8,045 ms with zero decoder/I2S errors.
  Pause, a text-tone interruption, resume and pocket lock preserved playback
  position; MP3 worker stack headroom was 13,772 bytes. This is a short fixture
  test, not broad codec/file-corruption or long-playback qualification.
- Synthetic Marauder AP JSON and its client relationship round-tripped through
  SD and USB. Invalid channel data was rejected before replacing the list.
  Marked target snapshots, SSID add/generate/save/reload, copy, rename,
  recoverable trash and traversal rejection were exercised without RF attacks.
- A combined recon mission produced valid JSONL and a finalized manifest with
  matching record count. The earlier fixture logged 78 records / 19,129 bytes.
  These private logs are excluded from Git. This checks persistence and format,
  not detection accuracy or persistent identity across randomized addresses.
- Read-only SPIFFS backup wrote 1,048,576 bytes with CRC32 `97ebd092`; complete
  USB export matched the corresponding original private recovery-image region
  byte for byte. No restore, partition change or filesystem format occurred.
- Non-WiGLE input was rejected before external upload. No WiGLE/WDG API
  credential or authenticated remote upload was exercised; server acceptance
  remains unvalidated.
- The initial QA run finished with zero I2C errors, zero display-transfer errors,
  zero radio-queue drops and a passing heap-integrity check. Its low loop-stack
  headroom (1,624 bytes) prompted an increase from 8 KiB to 16 KiB before the
  final build. MP3 scratch/stack remain in PSRAM.

Physical red-button battery shutdown, long-term battery/thermal behavior,
headphone music quality across real albums, and every individual device-family
or attack peer effect remain separate acceptance checks. No SIM call, cellular
voice bridge, inbound SMS delivery, or audible real-tracker result is claimed.

Final device checks additionally verified both AP and station MAC randomization,
driver readback, and restoration of both factory addresses. The initial NULL-mode
attempt was rejected with `ESP_ERR_WIFI_MODE`; selecting the interface mode while
the driver is stopped resolved it, followed by a return to idle and driver restart.
TCP open/closed tests passed through the new batch-connect path as well as the
single-connect and ICMP loopback paths. An active music file and its parent
directory could not be copied/renamed by the file manager. Four ten-second combined
radio samples held internal heap at 54,708 bytes and PSRAM at 1,820,216 bytes,
with 10,684 bytes of loop-stack headroom, zero queue/I2C/display errors and passing
heap integrity. By the last sample, 378 Wi-Fi frames and 1,895 BLE advertisements
had been observed. This remains a short engineering soak, not a field release test.

The owner then confirmed MP3 playback and the physical red-button short-tap
lock/unlock and held shutdown/restart sequence on the connected sample. A
battery-only electrical power-cut measurement remains unperformed. The final
0.5 engineering image is **1,757,792 bytes**, SHA-256
`9072e588c18039d143432ff62339b1839ddcbf0b1be06d24551ccc74e6d1b4f6`.
It was flashed only at `0x10000`, verified by the flashing tool, and retained in
the private recovery directory. Final UI captures were inspected for layout;
the RTTTL, LED and mission screenshots are included in the repository.


The final USB check found both the application line buffer and the framework RX
queue still limited long console commands. They now hold 1,152 and 2,048 bytes,
respectively. A 100-note RTTTL command exceeding the former 256-byte limit saved
and read back correctly; the original four tones were restored and compared.
An oversized 1,200-character line was rejected, and the next command succeeded.
A copy command with two long SD paths also completed and exported byte-exactly.
Heap integrity and display diagnostics passed afterward. No default melody or
volume was changed by this fix.


## 0.6 cellular, hotspot and SD preview — 2026-10-16

- The activated Mint SIM was blocked from LTE by the modem's saved WCDMA-only
  network setting. Automatic selection restored EPS registration; Mint LTE
  bands 2 and 4 were observed. Context 1 now uses `Wholesale` / IPv4+IPv6;
  existing IMS and emergency contexts were preserved. The T-Mobile VoLTE MBN
  was already selected/active; IMS was enabled and read back after a restart.
- Cellular PPP runs through CMUX while AT call/status commands retain their
  channel. A request explicitly bound to the PPP interface returned HTTP 200.
  A laptop joined the WPA2 hotspot, received DHCP, resolved a name using the
  cellular DNS server and fetched HTTP 200 through the phone's NAT. The client
  sockets were bound to Wi-Fi to exclude the laptop's other internet interface.
  Its previous Wi-Fi connection was restored after the test.
- Hotspot start/stop and PPP return to ordinary AT operation passed. Network-only
  startup no longer initializes unused BLE, leaving about 92 KB of internal
  heap in the measured hotspot state instead of about 34 KB. Heap-integrity
  checks passed. This is a short functional check, not throughput, thermal or
  battery endurance qualification; the modem UART remains at 115200 baud.
- The owner's 64 GB card mounted at 62,883,102,720 bytes and passed the dedicated
  write/read test without formatting. Directory enumeration now yields between
  small batches, retains 32 entries per page, and text previews page through
  168-byte chunks. Cellular and SD-browser framebuffer layouts were inspected.
- A 600-note synthetic RTTTL file larger than the old USB/text limit loaded from
  SD, read back exactly and completed playback with zero audio errors. The
  original call tone was restored. The new bounds are 8,192 bytes, 1,024 notes
  and ten minutes. No complete copyrighted game theme was added.
- The call investigation isolated a PCM compatibility problem. The original
  2.048 MHz / 8 kHz setting connected calls but exceeded the ESP32-S3's 128-bit
  frame limit. Lower 256/1024 kHz settings caused calls to fail; restoring the
  original setting restored call setup. Modem-master mode had transfer errors.
  Using 16 kHz samples and eight 16-bit slots preserves 2.048 MHz within the
  frame limit. Local tone and live-call PCM transfers then had zero errors;
  **the owner confirmed speech in both directions on the new call**. The modem
  accepted `+QDAI: 1,1,0,4,0,1,1,1`. Earlier release reports (`6,264` and `0,21`)
  are retained privately and are not treated as a general carrier diagnosis.
- GNSS start/status/stop commands worked, but no position fix was obtained in
  the indoor trial. Recon missions can retain unlocated Wi-Fi/BLE observations;
  no measured-coordinate or geolocated WiGLE claim is made.
- Portable tests pass 29 groups plus the band protocol tests, including 40,000
  malformed/random radio inputs and 40,000 malformed companion packets. Both
  the MP24 image and compile-only C3 core build pass. The Maker Band still has
  no complete recovery backup or verified pinout and is not flashable yet.

SMS delivery/inbox, long-duration calling, a GNSS fix, sustained hotspot use,
Maker Band hardware pairing and the public dual-device web flasher remain open.
Private identifiers, credentials, recovery images and captures are excluded from
Git. Current modem settings are recorded in the private diagnostic logs.

After the successful two-way call, the final image again returned HTTP 200 from
the PPP-bound internet test and started the hotspot with NAT enabled. Internal
heap was 92,276 bytes, heap integrity passed, and display/I2C error counts were
zero. The test ended with data and hotspot stopped. Modem readback retained
automatic network selection, enabled IMS and the working 16 kHz PCM setting.

The tested 0.6 engineering application is **1,854,128 bytes**, SHA-256
`f90fc6939a417b21195b87b80c504620c6303a47c34496f30d84364285bf2942`.
It was written only at `0x10000` after verifying the connected chip and private
full-flash recovery backup; the flashing tool verified the write. A copy of this
application is retained privately alongside the original recovery files.

## Battery indicator and theme logos — 2026-10-16

- The sample's recovered ADC1 channel 2, divider factor and clamp/charging
  assignments were added to the hardware notes. eFuse ADC calibration initialized
  successfully. USB-connected samples measured approximately 4.58–4.59 V on the
  shared rail and displayed CHG with no misleading percentage.
- The owner confirmed a percentage appeared after unplugging. A bounded RAM
  history independently recorded 4,111–4,116 mV with USB host and charging inputs
  both clear, followed by 4.58–4.59 V with both asserted after reconnecting. This
  validates the source transition, not the accuracy of a complete discharge
  curve or a remaining-hours estimate.
- Native checks pass 30 groups plus the band tests. Battery cases cover invalid
  and stale samples, USB/charging suppression, transition filter reset, low
  charge, bounded monotonic percentage and the millisecond clock wrapping.
- Six saved theme choices now select home artwork. The four original theme
  indices are retained; Biscuit Shop and Marauder are appended. Owner-supplied
  logos from Dragon Detector 0.13.1 are retained unchanged as source assets and
  fitted for this display. The BWM boot asset is unchanged.

GitHub Pages was checked during this update: the repository reports
`has_pages: false` and its standard Pages URL returns HTTP 404. A HackerPhone
web flasher had not yet been published at that point. See the 2026-10-18 update below.

All six home-screen framebuffers were inspected on the final image. LTE remained
registered, heap integrity passed, and I2C/display error counts were zero. The
application is **1,885,856 bytes**, SHA-256
`ceb7ef73de25b7220ed98c986795fed44169084a087093f5bd18479d67e37991`.
The matching-chip/recovery check and application-only write at `0x10000` passed;
the flashing tool verified the write. Private recovery files and unplug history
remain excluded from Git. VTS Red was restored after the six-theme visual check.

## Web distribution — 2026-10-18

The existing hardware-tested 0.6 battery/themes application is packaged in a
static browser installer. Its 23 automated safety tests pass, including blocked
wrong-chip/layout/security states, failed or unsaved backups, corrupt images,
device changes, write/read-back errors and concurrent install requests. Chrome
desktop and narrow-layout checks pass without JavaScript errors; cancellation
and unsupported-browser states leave installation disabled.

Only `web/` is deployed through Cloudflare Pages. The Shopify page and navigation tab
link to the full installer for USB access. The published application is the same
1,885,856-byte image and SHA-256 recorded above. The browser serial path itself
has not yet been tested against the physical sample. Daily power validation,
complete recovery drills, SMS inbox and live band pairing remain unfinished.


## 2026-10-24 — 0.7 phone controls and Marauder 1.19.2 navigation

- The connected sample was registered on Mint LTE with the saved 16 kHz PCM
  configuration intact. An initial bounded outgoing attempt stayed dialing.
  After a modem restart and the firmware update, an owner-authorized call to
  the owner's other phone reached CLCC alerting and active states. The bridge
  transferred 3,361 frames with zero I2S errors before the call ended. The owner
  subsequently confirmed: **"Speech works both ways."** Two-way speech on this
  0.7 test call is therefore confirmed, alongside call setup and transfers.
  The restart and code changes were not isolated in an A/B hardware test.
- Call requests queue behind background status polls; native transcripts cover
  cancellation, single dispatch, answering, hang-up and timeout recovery. Failed
  UART writes return a failure. Audio starts during answering and can restart
  after rapid redial while a previous worker closes.
- The actual top bar displayed four bars at −73 dBm. Unknown/stale readings and
  offline service are handled separately; CSQ is not a VoLTE availability test.
- A synthetic contact was added through the keypad UI, survived a hardware
  restart, was edited and then deleted. No fixture number remains in the phone's
  address book. Native tests interrupt a save at every byte boundary, check
  corruption and generation wrap, reject malformed fields, and exercise the
  64-entry limit and ambiguous caller suffixes.
- WiFi-only scanning leaves BLE uninitialized until required. Real WiFi, BLE
  and combined scans were exercised after CSI. Heap integrity remained valid;
  observed stack high-water headroom stayed above 8 KiB. Home stops radio tools.
- CSI received 56 accepted same-source samples, calibrated, and displayed a
  changing score. The bounded queue reported 52 drops under live traffic;
  stopping disabled CSI and freed its queue. This is not a controlled motion
  or occupancy accuracy test. No active attack or broad tracker sweep was run.
- 37 native groups, the band tests and both 40,000-input malformed-data sweeps
  passed. The MP24 application compiled at 1,904,672 bytes. SHA-256:
  `ffbdc4ac7a6807d798815b45529a87a9d3f7f9549119a077766f71e3bca6ace0`.
  The connected chip and original private recovery checksum were checked;
  only the application at 0x10000 was written, with esptool verification passing.
  A separate optional stub-based full-flash read failed with serial-stream loss;
  a subsequent loader reset restored the unchanged running 0.7 application.
  It did not produce a new verified full recovery backup. The original verified
  backup remains private and intact. No factory image, partition erase or SD
  format was used.
- The feature ledger now covers all 95 mode identifiers in Marauder v1.19.2,
  commit `be4f42811538177f0f18e6ef6f5f681c297942e5`, including CSI. Hardware-only
  gaps and unverified peer effects remain explicitly marked.

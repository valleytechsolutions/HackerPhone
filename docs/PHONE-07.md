# Phone controls in the 0.7 engineering preview

The top bar now includes four cellular signal bars alongside the battery indicator.
They are derived from the modem's `AT+CSQ` RSSI, not LTE RSRP: thresholds are
−109, −101, −91 and −81 dBm. A question mark means the reading is unknown or more
than 60 seconds old; an orange slash means the modem is offline or unregistered.
Bars indicate received signal strength, not confirmed VoLTE service.

## Contacts

Open **Contacts → Add contact**. Enter a name using the number keys as a multi-tap
keypad. `*` changes case, `#` or Right starts a new letter immediately, and B
erases. A moves to the number; `*` at the start enters `+`. A then saves.

Select a contact for **Call**, **Text message**, **Edit**, or **Delete**. Deleting
requires a separate confirmation. The dialer also offers D for Contacts and `#`
to save the entered number. Names support 24 printable ASCII characters; numbers
support an optional `+` and up to 20 digits. There are 64 entries.

Contacts are saved in two alternating, versioned, checksummed NVS records, read
back before the new copy becomes current. Neither an SD card nor a SIM is needed
to create a contact. The last intact generation can survive an interrupted save.
This is a local address book, not SIM/cloud synchronization or encrypted storage.
Caller lookup prefers the complete number; a unique last-ten-digit match also
handles the common local-versus-international presentation. Ambiguous suffixes
do not resolve to a name.

## Calls

Call, answer and hang-up requests can wait behind a short background modem status
query without being rejected as busy. A queued call is sent once; a timeout,
network loss or cancellation does not retry it. B cancels an unsent queued dial.
Hang-up during an outstanding dial/answer waits for that command's result, so it
can still take up to the modem command timeout. Failed UART writes are reported
as failures rather than accepted calls.

Answering now starts the PCM bridge during answer setup. A rapid redial also
waits for the preceding audio worker to close before creating the next bridge.
`NO CARRIER`, `BUSY` and `NO ANSWER` are retained for failed call setup. The
existing 16 kHz sample-specific PCM settings remain unchanged.

An `ATD` acknowledgement is not a connected call. CLCC alerting and active states,
audio-transfer health, and an actual speech test are separate acceptance checks.
The owner confirmed speech in both directions on the tested 0.7 call.
See [cellular setup](CELLULAR.md) and [measured validation](VALIDATION.md).

## Security navigation

The home **Security** tab now opens **WiFi** and **Bluetooth** categories. WiFi
has **Sniffers**, **Scanners**, **Attacks**, target/list settings, SSIDs, channel
analysis and connected-network tools. Bluetooth has scanners, attacks, analyzer,
fox hunt, GATT and FindMy monitoring. **FindMyBeep / sound** selects a tracker
before the existing sound-request review; **FindMy live sound** retains its timed
session review. Device selection never starts an attack by itself.

The existing flat menu remains under **All tools (classic menu)**. C stops radio
tools and returns Home. WiFi-only listening no longer initializes the BLE
controller just to scan WiFi. Calls have priority over recon and transmission.

The reference inventory is [Marauder v1.19.2](https://github.com/justcallmekoko/ESP32Marauder/releases/tag/v1.19.2),
95 mode names. This independent implementation does not claim exact parity or
validated peer effects; see the [complete capability ledger](marauder-modes.json).

**WiFi → Sniffers → CSI motion monitor** is experimental. It listens on one
channel and calibrates one source/PHY format for at least four seconds and 32
samples. Keep the phone still; A recalibrates and Left/Right changes channel.
The graph measures normalized LLTF amplitude-shape changes. It ignores the first
four CSI bytes and never combines different sources into the same baseline.
Changes in the phone, transmitter, multipath or interference can change the
score. It is not a validated person, occupancy or surveillance detector.
The CSI queue exists only during use and is released on stop or call priority.
The driver integration follows [Espressif's CSI interface](https://docs.espressif.com/projects/esp-idf/en/v5.5.4/esp32s3/api-guides/wifi.html).

## USB diagnostics

- `SIGNAL`: current bar count (`-1` unknown), RSSI and sample age.
- `CONTACTS`: open the address book. `CONTACTS STATUS`: count/storage state only.
- `TOOLS`: open the new security root.
- `CSI STATUS`, `CSI STOP`: inspect or stop the experimental monitor.
- `UI KEY A` (or B/C/D, UP/DOWN/LEFT/RIGHT, ENTER, STAR/HASH, 0–9): the same
  explicit action as the keypad. `UI STATE`: screen/menu indices for UI checks.

These controls operate the local phone; a Call/Send action still makes a real
call or submits a message. Native tests use synthetic records and do not use USB.

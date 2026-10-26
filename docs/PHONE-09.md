# HackerPhone 0.9 — conversations and classic phone controls

Messages remain grouped by contact. The home layout, chosen theme, wallpapers,
cellular audio settings and saved photos are preserved.

## Read and reply

Open **Messages**. Each conversation has a contact name or number and a second
line with a preview. New messages show a count. **A** opens the highlighted item;
**B** returns. Inside a conversation, **Write reply** is first and messages are
newest first. Unread entries have an asterisk; outgoing entries start with `Me:`.
Opening a message saves its read status. Older archives with no read-status field
are treated as already read on the first upgrade.

In a text, **A** replies, **Up/Down** scroll through word-wrapped pages, **B**
returns to the same conversation entry, and **D** opens **Reply / Call sender /
Save number**. Photo messages retain **Download photo / View photo** and **Reply**.
Downloading or viewing a photo never selects it as a wallpaper.

## Write and save drafts

Choose **New message**, then a contact or **Enter phone number**. The keypad uses
multi-tap letters; **0** inserts a space, **1** offers punctuation, **#** changes
case, **\*** commits the current letter, and **Left/Right** move the cursor.
**B** erases a character. **D** saves and returns to the conversation. **A** opens
review; a second **A** explicitly sends. While sending, the screen says to wait.
After carrier acceptance, **A:Done** returns without sending the message again.
Failed or uncertain submissions remain visible and never automatically retry.

Up to **eight drafts, one per contact/number**, are stored in NVS. They save after
two seconds without typing and before leaving the editor or switching contacts.
**Saved drafts** resumes any of them. A full draft book refuses a ninth draft;
it does not overwrite an existing one. Finish a draft or erase its text and
leave the editor to free a slot. The previous single draft is imported on the
first upgrade, with its legacy NVS keys retained for recovery. Alternating,
checksummed storage copies are read back after each save.

The composer remains limited to one SMS and 160 input bytes. The modem encoder
checks the actual GSM-7/UCS-2 limit before review/send. It does not silently split
or truncate. Carrier acceptance is not a delivery/read receipt.

## Calls

**Phone** opens **Dial number / Contacts / Recent calls**. Digits from Home still
start direct dialing. In the dialer, **A** calls the entered number (or opens
Contacts when empty), **B** erases, **D** returns, and **#** saves the number.
During a call, **B:End call** replaces the dial controls. For incoming calls,
**A:Answer** and **B:Decline** are shown; after the call, **B:Back** is shown.

The last **32 calls** are stored as Dialled, Received, Missed or Declined. Select
an entry to call, write a text or save its number. Connected duration is shown
when available. The list is chronological but does not invent wall-clock dates;
clock synchronization and dated call records are not part of this update.
Only calls observed by this firmware appear. Private/withheld numbers cannot
be called or texted through the list.

## Storage and recovery

- The newest **1,024 messages** are indexed, up from 128. Full bodies are read
  from SD only when opened; a 136 KiB metadata index supplies list previews.
  The selected message remains stable if a new message arrives while reading.
- Existing `/hackerphone/messages/history.jsonl` is read in place and appended
  to. Upgrading does not rewrite, delete or format the archive. Older records
  beyond the visible index remain in that file and can be exported over USB.
- The archive bound rises from 2 MiB to **32 MiB**, with a separate **4 MiB**
  read-status journal at `/hackerphone/messages/read.jsonl`. The deduplication
  index still bounds received-message fingerprints to **16,384** per archive.
  Storage errors/full limits stop further saves and are reported; there is no
  automatic purge, compaction, unlimited history or on-device deletion feature.
- Complete valid rows are replayed; malformed, oversized and incomplete final
  rows are ignored. Interrupted sends restore as uncertain and are never resent.
  SIM/modem copies are not deleted by import. Multipart SMS segments remain
  separate numbered records; they are not automatically joined.
- Without SD at boot, the newest **32 messages** are available in RAM until
  restart. Drafts and recent calls still use NVS. SD insertion requires restart
  to select persistent history; SD read/write failures never format the card.
- History, drafts and recent calls are private but **not encrypted**. Do not
  include SD exports or NVS backups in public firmware/resource packs.

USB `PHONE MEMORY` reports only readiness/counts/capacity, not message bodies,
numbers or drafts. `MESSAGES` opens the conversation list and reports inbox state.

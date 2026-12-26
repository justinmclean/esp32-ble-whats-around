# What's Around Me

An M5Stack CoreS3 that listens to Bluetooth Low Energy and sorts everything nearby by kind
(phones, computers, watches, earbuds, trackers, TVs and more) and maker, as a live count.
It scans passively and sends nothing, except when you open one device's detail and it asks that device for more.

![The summary, one kind's makers, and close by only](docs/screens.png)

*All devices heard in the last minute, the makers of one kind, and only those close by.*

## How it works

Most Bluetooth devices send a short advert several times a second, and an advert says more
than you might think. The app looks for these clues in order, most reliable first, and
sorts each device by the first one it finds:

- **Trackers.** AirTags and other Find My tags, SmartTags, Tiles, Google Find My Device tags,
  Chipolos, and any tracker that follows DULT (service `FCB2`), a draft standard from Apple
  and Google for detecting unwanted trackers.
- **Apple's Continuity messages** (maker ID `0x004C`). One advert can carry several, each
  with a type: AirPods and Beats send proximity pairing (`0x07`), Apple TVs and HomePods
  send AirPlay (`0x09`), Apple Watches send Magic Switch (`0x0B`), and iPhones, iPads and
  Macs send Nearby Info, Handoff, AirDrop and others. Only iPhones (and iPads with mobile
  data) offer Instant Hotspot (`0x0E`), so those count as phones, and a device looking for
  a hotspot (`0x0D`) is a Mac or an iPad.
- **Microsoft's device beacon** (`0x0006`), which says if it is a Windows PC, an Xbox or a
  phone.
- **Appearance**, an optional field in the Bluetooth standard where a device states its
  type, such as phone, watch, keyboard or heart-rate monitor. Many devices leave it out.
- **Service IDs**: heart rate, cycling and scale services are fitness kit, HID is a
  keyboard or mouse, Xiaomi, SwitchBot, BTHome and Bluetooth mesh are home sensors and
  lights, and Google Fast Pair, Sennheiser and Harman are earbuds. Two of Google's service
  IDs are sent by Android phones for features like sharing with nearby devices, so they
  count as Android or Google.
- **Names.** Some devices broadcast a name, and it often says what they are: "[TV] Samsung"
  is a television, and "WH-1000XM4" is a pair of Sony headphones. Names are shown on screen
  while a device is in range, and saved only in the log of unknown devices (below).
- **The maker alone**, for makers that make one kind of thing, such as Garmin, Bose and
  Logitech. The maker can come from the advert's maker or service ID, or from the device's
  address (below).

Apple adverts with nothing readable go in **Apple, other**. Most of these send only
message `0x16` or `0x1C`, which no public source documents. `0x16` sometimes arrives in
the same advert as an AirPlay message, so Apple TVs and HomePods are among the devices
that send it. Anything else is **Unknown**.

Each device is shown with the best maker name the app can find, in this order: its own list
of makers; the IEEE address register, for devices with a fixed public address; the
Bluetooth SIG's full lists of maker IDs and service IDs; then the register again, for
addresses registered to a radio chip maker such as Espressif, shown as "Espressif chip".
The register comes before maker IDs because some devices send another company's ID:
Logitech's mice and keyboards send one that reads as IBM's, and Bose's reads as SGL
Italia's. Maker ID `0x0000` is a placeholder many devices send, so it is ignored. The
SIG lists are built into the app; the register is about 1.3 MB, so it goes on the SD card
(see [Run it](#run-it)).

Devices are counted over the last minute. Phones and computers change their Bluetooth
address every 15 minutes or so, so one device can briefly count twice when it changes.
**Close by** counts only devices stronger than −70 dBm, about the same room.

## Using it

The summary lists each kind with its count, most first. Tap a kind to list its devices,
nearest first, by name or maker, eight at a time: **Next 8** steps through a longer list. Tap a device for its detail: name, kind, maker, signal
and rough distance, whether it is getting closer or moving away, how long it has been
around, how often it advertises, whether its address is fixed (a gadget) or changes (a
phone or computer), and for Apple devices, which messages it sends, such as Handoff or
AirDrop.

If the kinds don't all fit, the last row is **More kinds**, which lists the rest, eight at
a time. **All**
and **Close by** switch between every device heard and only those close by.

Opening a device's detail is the only time the app sends anything. If the device accepts
connections, the board connects to that one device, reads its name, maker, model and
firmware from the standard Generic Access and Device Information services, then
disconnects. Many devices don't accept connections, including most phones and Apple's
AirPlay devices, and some, such as Tiles, won't answer a stranger. The detail screen then
shows "takes no connections" or "it didn't answer" instead.

## Logging devices

With an SD card in, the app logs each **Unknown** device to `/whats-around/unknown.jsonl`
on the card, so you can work out later what it is. Without a card nothing is logged.

It also logs every device, sorted or not, to `/whats-around/all.jsonl`, to check and
train the sorting against. This is on at each start: send `all` over USB serial (115200)
to turn it off, and again to turn it back on.

Each line is one JSON object. Fields a device doesn't send are left out.

| Field | What it is |
|---|---|
| `boot` | A random ID picked at each start, to group one session's lines |
| `ms` | Milliseconds since the board started |
| `rtc` | Date and time from the board's clock, if it has been set |
| `addr`, `addr_type` | The real Bluetooth address, and `public` or `random` |
| `fixed` | `true` for a public or random static address (a gadget), `false` for one that changes |
| `connectable` | Whether it takes connections |
| `rssi` | Signal strength in dBm. A device that gets much closer is logged again, so its highest `rssi` shows how close it came |
| `kind` | The kind the app sorted it as, such as `Earbuds, headphones` or `Unknown` |
| `maker` | The maker's name, if the app knows the maker ID |
| `oui`, `oui_chip` | The maker the address is registered to, and `true` if that is a radio chip maker |
| `adv`, `rsp` | The raw advert and scan response, in hex |
| `name` | The advertised name |
| `flags` | The flags byte, in hex |
| `tx_power` | The advertised transmit power, in dBm |
| `appearance` | The appearance value, in hex |
| `mfr_id`, `mfr_data` | The manufacturer (company) ID and the bytes after it, in hex |
| `uuids` | Service UUIDs (16, 32 and 128-bit), as listed or with service data |
| `svc_data` | Service data, by UUID, in hex |

The app scans passively, so devices never send a scan response and `rsp` is always empty.

To keep the logs from repeating themselves, each address is logged the first time it is
seen in a session (for `unknown.jsonl`, the first time it sorts as Unknown). It is logged
again if its advert changes, at most once every 5 minutes, or if it is at least 10 dB
stronger than any earlier line and -85 dBm or better. A device that sends several kinds of
advert can be logged as Unknown before a later advert sorts it, so a few lines of
`unknown.jsonl` may be devices the app does sort. When `unknown.jsonl` reaches 4 MB it is
renamed `unknown.old.jsonl`, replacing any older one, so it never takes more than about
8 MB. `all.jsonl` does the same at 32 MB, so it stays under about 64 MB.

On the Mac, with the card mounted:

```bash
jq -r '[.mfr_id // "-", (.uuids // [] | join(" "))] | @tsv' /Volumes/*/whats-around/unknown.jsonl | sort | uniq -c | sort -rn
```

counts the unknowns by maker ID and service UUIDs, the clues to teach the app next.

To check new rules against a log, run the app's sorting over it on the Mac:

```bash
mkdir -p build && c++ -O2 -std=c++17 -I firmware/src tools/replay.cpp -o build/replay
build/replay unknown.jsonl build/oui.bin
```

It prints how many adverts each kind and maker would get, then the names still Unknown.
Leave out `build/oui.bin` to replay without the address register.

## Privacy

Addresses are scrambled with a random number picked at each start. Real addresses (needed
to ask a device for detail), names and answers are kept in memory for a minute after a
device was last heard. Nothing is sent anywhere.

The one exception to keeping nothing is the log of unknown devices above: with an SD card
in, it saves those devices' real addresses, names and adverts to the card. Take the card
out if you don't want that. Phones and computers change their address every 15 minutes or
so, but gadgets with fixed addresses can be recognised again from the log.

## Run it

Needs [PlatformIO](https://platformio.org). From `firmware/`:

```bash
pio run -t upload
```

If the upload can't connect, hold the reset button for about 3 seconds until the green
light comes on, then upload again.

For maker names from device addresses, put the IEEE address register on the SD card. From
the repo:

```bash
python3 tools/make_names.py
cp build/oui.bin /Volumes/<card>/whats-around/oui.bin
```

`make_names.py` downloads the Bluetooth SIG's assigned numbers and the IEEE register (as
Wireshark publishes it), writes `firmware/src/bt_names.h` and `build/oui.bin`. Run it again
to pick up new makers, then rebuild the app. Without `oui.bin` on the card, the app works
as before, just without names from addresses.

Everything the app recognises by name, service ID or maker is in one list,
`firmware/src/rules.h`. To add a device, add a line to it. Many of its products come from
[Fieldwatch](https://github.com/OffGridPete/Fieldwatch)'s catalogue. To add what is new there,
without changing any rule already on the list, run this and rebuild the app:

```bash
python3 tools/add_fieldwatch.py --new
```

After changing the list, check that nothing comes out as the wrong kind:

```bash
python3 tools/check_rules.py
```

Over serial (115200):

- `log` prints the counts every 5 seconds.
- `unknown` lists the maker and service IDs of the unsorted devices.
- `ages` shows how long addresses live, by kind: a check that each address is one device.
- `apple` counts the devices sending each Apple message type, the other types they send,
  and what they were sorted as.
- `shot` sends the screen to `tools/screenshot.py`.
- `tap X Y` touches the screen there.

## Licence

MIT (`LICENSE`). The products from Fieldwatch are also MIT (`LICENSE-Fieldwatch`).

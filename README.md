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
  while a device is in range, but never saved, logged or sent.
- **The maker alone**, for makers that make one kind of thing, such as Garmin, Bose and
  Logitech.

Apple adverts with nothing readable go in **Apple, other**. Most of these send only
message `0x16` or `0x1C`, which no public source documents. `0x16` sometimes arrives in
the same advert as an AirPlay message, so Apple TVs and HomePods are among the devices
that send it. Anything else is **Unknown**.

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

If the kinds don't all fit, the last row is **More kinds**, which lists the rest. **All**
and **Close by** switch between every device heard and only those close by.

Opening a device's detail is the only time the app sends anything. If the device accepts
connections, the board connects to that one device, reads its name, maker, model and
firmware from the standard Generic Access and Device Information services, then
disconnects. Many devices don't accept connections, including most phones and Apple's
AirPlay devices, and some, such as Tiles, won't answer a stranger. The detail screen then
shows "takes no connections" or "it didn't answer" instead.

## Privacy

Addresses are scrambled with a random number picked at each start. Real addresses (needed
to ask a device for detail), names and answers are kept only in memory, for a minute after
a device was last heard. Nothing is saved, logged or sent anywhere.

## Run it

Needs [PlatformIO](https://platformio.org). From `firmware/`:

```bash
pio run -t upload
```

If the upload can't connect, hold the reset button for about 3 seconds until the green
light comes on, then upload again.

Over serial (115200):

- `log` prints the counts every 5 seconds.
- `unknown` lists the maker and service IDs of the unsorted devices.
- `ages` shows how long addresses live, by kind: a check that each address is one device.
- `apple` counts the devices sending each Apple message type, the other types they send,
  and what they were sorted as.
- `shot` sends the screen to `tools/screenshot.py`.
- `tap X Y` touches the screen there.

## Licence

MIT (`LICENSE`).

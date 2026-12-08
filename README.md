# What's Around Me

An M5Stack CoreS3 that listens to Bluetooth Low Energy and sorts everything nearby by kind
(phones, computers, watches, earbuds, trackers, TVs and more) and maker, as a live count.
It just listens: it scans passively and sends nothing.

![The summary, one kind's makers, and close by only](docs/screens.png)

*All devices heard in the last minute, the makers of one kind, and only those close by.*

## How it works

Most Bluetooth devices send a short advert several times a second, and an advert says more
than you might think. Each one is sorted by the most telling thing in it:

- **Trackers.** AirTags and other Find My tags, SmartTags, Tiles, Google Find My Device tags,
  Chipolos, and any tracker following DULT, the unwanted-tracker standard Apple and Google
  are writing at the IETF (service `FCB2`).
- **Apple's Continuity messages** (maker ID `0x004C`). One advert can carry several, each
  with a type: AirPods and Beats send proximity pairing (`0x07`), Apple TVs and HomePods
  send AirPlay (`0x09`), Apple Watches send Magic Switch (`0x0B`), and iPhones, iPads and
  Macs send Nearby Info, Handoff, AirDrop and others.
- **Microsoft's device beacon** (`0x0006`), which says if it is a Windows PC, an Xbox or a
  phone.
- **Appearance**, a standard field some devices use to say what they are.
- **Service IDs**: heart rate, cycling and scale services are fitness kit, HID is a
  keyboard or mouse, Xiaomi, SwitchBot, BTHome and Bluetooth mesh are home sensors and
  lights, Google Fast Pair, Sennheiser and Harman are earbuds, and Google's own services
  mostly come from Android phones.
- **Names**, such as "[TV] Samsung" or "WH-1000XM4". A name is used to sort the device,
  then dropped. Names are never shown, kept or logged, as they often contain a person's
  name.
- **The maker alone**, for makers that make one kind of thing, such as Garmin, Bose and
  Logitech.

Apple adverts with nothing readable go in **Apple, other**. Most of these send only
message `0x16` or `0x1C`, which no public source documents. Some devices send `0x16` next
to AirPlay, so Apple TVs and HomePods use it; the UxPlay project calls it a message for
setting up direct Wi-Fi between devices. `0x1C` is always 9 bytes, a fixed `0x29` then 8
bytes that change from device to device. Anything else is **Unknown**.

Devices are counted over the last minute. Phones and computers change their Bluetooth
address every 15 minutes or so, so one device can briefly count twice when it changes.
**Close by** counts only devices stronger than −70 dBm, about the same room.

## Using it

The summary lists each kind with its count, most first. Tap a kind to see its makers and
how strong the nearest one is. If the kinds don't all fit, the last row is **More kinds**,
which lists the rest. **All** and **Close by** switch between every device heard and only
those close by.

## Privacy

Addresses are scrambled with a random number picked at each start, and kept only in
memory for a minute. Nothing is stored or sent.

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
- `apple` lists the devices sending Apple's `0x16` and `0x1C`, the other Apple messages
  they send, and some raw adverts.
- `shot` sends the screen to `tools/screenshot.py`.
- `tap X Y` touches the screen there.

## Licence

MIT (`LICENSE`).

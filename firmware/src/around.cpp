// What's around me, on the M5Stack CoreS3 / CoreS3 SE: listens to Bluetooth Low Energy and
// sorts everything nearby by kind (phones, computers, watches, earbuds, trackers, TVs...)
// and maker, as a live count. It scans passively; it only sends when asking one device.
//
// Most Bluetooth devices advertise several times a second, and an advert says more than you
// might think. In order of trust:
//   - Trackers: Apple Find My, SmartTag, Tile, Google Find My Device and Chipolo shapes, as
//     in the tracker detector, and DULT (service FCB2), Apple and Google's unwanted-tracker
//     standard.
//   - Apple Continuity (maker data 0x004C): the type byte says what it is about. Proximity
//     pairing (0x07) comes from AirPods and Beats, AirPlay (0x09) from Apple TVs, HomePods
//     and Macs, and Nearby Info, Handoff, AirDrop and others from iPhones, iPads and Macs.
//     Two tell them apart: only iPhones (and iPads with mobile data) offer Instant Hotspot
//     (0x0E), and Macs and iPads look for one (0x0D).
//   - Microsoft (0x0006): Windows PCs, Xbox and phones with Phone Link say their device type.
//   - Appearance (AD type 0x19): a standard field that says what the device is.
//   - Service IDs: heart rate, cycling and scale services are fitness kit, HID is a keyboard
//     or mouse, Xiaomi, SwitchBot and BTHome are home sensors, Google Fast Pair is earbuds.
//   - Names: some devices send a name, such as "[TV] Samsung" or "WH-1000XM4". A name helps
//     sort the device and is shown on screen while the device is heard, and held in memory
//     for a minute. It is saved only in the log of unknown devices below.
//   - The maker ID alone, for makers that make one kind of thing (Garmin, Bose, Logitech).
// Apple adverts with no message we can read are "Apple, other". Anything else is "Unknown",
// with its maker if the advert has one.
//
// Phones and computers change their Bluetooth address every 15 minutes or so, so devices are
// counted over the last minute: one device can briefly count twice when it changes.
// Addresses are scrambled with a random number picked at each start.
//
// Unknown devices are logged to the SD card, if one is in, so they can be worked out later:
// /whats-around/unknown.jsonl, one JSON object per line, with the real address, name and the
// advert's raw bytes and fields. Each address is logged the first time it is Unknown in a
// session, then again only if its advert changes, at most once every 5 minutes. At 4 MB the
// file becomes unknown.old.jsonl, replacing the last one, so the log stays under about 8 MB.
// Nothing else is saved.
//
// Tap a kind to list its devices, nearest first; tap a device for its detail: name, maker,
// signal and rough distance, closer or farther, how long it has been around, whether its
// address is fixed, and which Apple messages it sends. Only then, and only that one device,
// is asked for more: if it takes connections, the board connects, reads its name, maker,
// model and firmware (the standard Generic Access and Device Information services), and
// disconnects. Everywhere else it only listens.
//
// Serial: "log" prints the counts every 5 s; "unknown" lists the maker and service IDs of
// unsorted devices; "ages" shows how long addresses live, by kind; "apple" counts the devices
// sending each Apple message type; "shot" saves the screen; "tap X Y" touches it.
#include <M5Unified.h>
#include <NimBLEDevice.h>
#include <SD.h>
#include <SPI.h>
#include "esp_random.h"
#include <ctype.h>

static const uint32_t WINDOW_MS = 60000;           // devices heard in the last minute
static const int CLOSE_DBM = -70;                  // "close by": about the same room

// ---- kinds and makers --------------------------------------------------------------------
enum Kind : uint8_t {
  K_PHONE, K_APPLE_DEV, K_MAC_IPAD, K_ANDROID, K_COMPUTER, K_TABLET, K_WATCH, K_EARBUDS, K_TRACKER, K_MEDIA, K_FITNESS, K_HOME, K_INPUT,
  K_BEACON, K_CAR, K_GAMING, K_APPLE_OTHER, K_UNKNOWN, K_NKIND
};
static const char *KIND[] = {"Phones", "iPhone, iPad or Mac", "Mac or iPad", "Android or Google", "Computers", "Tablets", "Watches",
                             "Earbuds, headphones", "Trackers", "TVs and speakers", "Fitness",
                             "Home sensors, lights", "Keyboards, mice", "Beacons", "Vehicles",
                             "Games", "Apple, other", "Unknown"};
static const uint16_t KIND_RGB[] = {0x05FF, 0xC618, 0x9CDF, 0x3666, 0x07E0, 0x2E8B, 0xFFE0, 0xF81F, 0xF800,
                                    0xFD20, 0xFB2C, 0x87F0, 0x8C9F, 0x7BEF, 0xA145, 0x5D1C, 0x8410, 0x4208};

struct Maker { uint16_t id; const char *name; Kind kind; };   // kind: K_UNKNOWN if it makes many
static const Maker MAKERS[] = {
  {0x004C, "Apple", K_UNKNOWN},      {0x0006, "Microsoft", K_UNKNOWN}, {0x0075, "Samsung", K_UNKNOWN},
  {0x00E0, "Google", K_UNKNOWN},     {0x0087, "Garmin", K_WATCH},      {0x006B, "Polar", K_FITNESS},
  {0x009E, "Bose", K_EARBUDS},       {0x012D, "Sony", K_UNKNOWN},      {0x0057, "Harman", K_EARBUDS},
  {0x01DA, "Logitech", K_INPUT},     {0x00C4, "LG", K_MEDIA},        {0x027D, "Huawei", K_UNKNOWN},
  {0x0171, "Amazon", K_UNKNOWN},     {0x038F, "Xiaomi", K_UNKNOWN},    {0x0499, "Ruuvi", K_HOME},
  {0x0969, "SwitchBot", K_HOME},     {0xEC88, "Govee", K_HOME},        {0x0059, "Nordic", K_UNKNOWN},
  {0x02E5, "Espressif", K_UNKNOWN},  {0x000F, "Broadcom", K_UNKNOWN},  {0x000A, "Qualcomm", K_UNKNOWN},
  {0x05A7, "Sonos", K_MEDIA},        {0x08AA, "DJI", K_UNKNOWN}, {0x067C, "Tile", K_TRACKER},       {0xFFFE, "Sennheiser", K_EARBUDS},   // 0xFFFE: not a company ID, so only its service ID (FDCE) finds it
  {0xFFFD, "Chipolo", K_TRACKER},      // the same, by its service ID FE33
};
static const int NMAKER = sizeof MAKERS / sizeof MAKERS[0];
static const uint8_t NO_MAKER = 0xFF;

static uint8_t makerIndex(uint16_t id) {
  for (int i = 0; i < NMAKER; i++) if (MAKERS[i].id == id) return i;
  return NO_MAKER;
}
static const char *makerName(uint8_t m) { return m == NO_MAKER ? "no maker ID" : MAKERS[m].name; }

// ---- reading an advert -------------------------------------------------------------------
struct Parsed {
  int company = -1;                      // maker data company ID
  const uint8_t *mdata = nullptr;        // maker data after the company ID
  int mlen = 0;
  int appearance = -1;
  uint16_t uuids[8];                     // 16-bit service IDs, listed or with service data
  int nUuid = 0;
  const uint8_t *sdata[4];               // service data after the ID, by uuid
  uint16_t sdataId[4];
  int sdataLen[4], nSdata = 0;
  char name[24] = "";
};

static void parse(const uint8_t *p, int len, Parsed &a) {
  for (int i = 0; i + 1 < len;) {
    int n = p[i];
    if (n == 0 || i + 1 + n > len) break;
    uint8_t type = p[i + 1];
    const uint8_t *d = p + i + 2;
    int dn = n - 1;
    if (type == 0xFF && dn >= 2 && a.company < 0) {
      a.company = d[0] | d[1] << 8;
      a.mdata = d + 2;
      a.mlen = dn - 2;
    } else if (type == 0x19 && dn >= 2) {
      a.appearance = d[0] | d[1] << 8;
    } else if ((type == 0x02 || type == 0x03) && dn >= 2) {
      for (int k = 0; k + 1 < dn && a.nUuid < 8; k += 2) a.uuids[a.nUuid++] = d[k] | d[k + 1] << 8;
    } else if (type == 0x16 && dn >= 2) {
      uint16_t u = d[0] | d[1] << 8;
      if (a.nUuid < 8) a.uuids[a.nUuid++] = u;
      if (a.nSdata < 4) {
        a.sdataId[a.nSdata] = u;
        a.sdata[a.nSdata] = d + 2;
        a.sdataLen[a.nSdata++] = dn - 2;
      }
    } else if ((type == 0x08 || type == 0x09) && !a.name[0]) {
      // Headphones that also do classic Bluetooth often name their LE side "LE_" or "LE-"
      // and the product ("LE_ATH-M50xBT2"): show the product's own name.
      if (dn > 3 && d[0] == 'L' && d[1] == 'E' && (d[2] == '_' || d[2] == '-')) d += 3, dn -= 3;
      int k = dn < 23 ? dn : 23;
      memcpy(a.name, d, k);
      a.name[k] = 0;
    }
    i += 1 + n;
  }
}

static bool hasUuid(const Parsed &a, uint16_t u) {
  for (int i = 0; i < a.nUuid; i++) if (a.uuids[i] == u) return true;
  return false;
}

static const uint8_t *sdataOf(const Parsed &a, uint16_t u, int &len) {
  for (int i = 0; i < a.nSdata; i++)
    if (a.sdataId[i] == u) { len = a.sdataLen[i]; return a.sdata[i]; }
  return nullptr;
}

static bool nameHas(const char *name, const char *word) {   // case-insensitive
  for (const char *s = name; *s; s++) {
    int k = 0;
    while (word[k] && tolower((unsigned char)s[k]) == tolower((unsigned char)word[k])) k++;
    if (!word[k]) return true;
  }
  return false;
}

// The appearance field's category (its top 10 bits), as the Bluetooth assigned numbers.
static int fromAppearance(int ap) {
  switch (ap >> 6) {
    case 1: return K_PHONE;
    case 2: return K_COMPUTER;
    case 3: return K_WATCH;
    case 5: case 10: case 33: case 34: case 39: case 40: return K_MEDIA;   // display, media player, audio, AV
    case 8: case 9: return K_TRACKER;                                       // tag, keyring
    case 13: case 16: case 17: case 18: case 49: case 50: case 52: return K_FITNESS;
    case 15: return K_INPUT;                                                // HID
    case 12: case 21: case 22: case 23: case 24: case 26: case 27: case 28: case 30:
    case 31: case 32: case 36: return K_HOME;
    case 35: return K_CAR;
    case 37: case 41: return K_EARBUDS;                                     // wearable audio, hearing aid
    case 42: return K_GAMING;
  }
  return -1;
}

// Apple maker data holds one or more Continuity messages: type, length, then that many bytes.
// Returns a bit per message type seen (types 0-31), and the Find My message's bytes if any.
static uint32_t appleTypes(const Parsed &a, const uint8_t **findMy = nullptr, int *findMyLen = nullptr) {
  uint32_t seen = 0;
  if (a.company != 0x004C) return 0;
  for (int i = 0; i + 1 < a.mlen;) {
    uint8_t type = a.mdata[i], len = a.mdata[i + 1];
    if (type < 32) seen |= 1u << type;
    if (type == 0x12 && findMy) { *findMy = a.mdata + i + 2; *findMyLen = min((int)len, a.mlen - i - 2); }
    i += 2 + len;
  }
  return seen;
}

// Kind of device, or -1 if the advert doesn't say.
static int classify(const Parsed &a) {
  int n;
  const uint8_t *d;
  // Trackers, as the tracker detector.
  const uint8_t *fm = nullptr;
  int fmLen = 0;
  uint32_t apple = appleTypes(a, &fm, &fmLen);
  if (fm) {
    if (fmLen >= 1 && fm[-1] == 0x19) {
      static const int sub[] = {K_APPLE_DEV, K_TRACKER, K_TRACKER, K_EARBUDS};   // status bits 4-5
      return sub[(fm[0] >> 4) & 3];
    }
    return K_TRACKER;                                  // short: a Find My accessory, owner close by
  }
  if (hasUuid(a, 0xFD5A) || hasUuid(a, 0xFEED) || hasUuid(a, 0xFEEC) || hasUuid(a, 0xFE33)) return K_TRACKER;
  if (hasUuid(a, 0xFCB2)) return K_TRACKER;          // DULT: Apple and Google's unwanted-tracker standard
  if ((d = sdataOf(a, 0xFEAA, n)) && n >= 1 && (d[0] == 0x40 || d[0] == 0x41)) return K_TRACKER;
  // Apple Continuity: any message type we know, the most telling first.
  if (apple) {
    auto has = [&](int t) { return (apple >> t) & 1; };
    if (has(0x07)) return K_EARBUDS;                   // proximity pairing: AirPods, Beats
    if (has(0x0B)) return K_WATCH;                     // Magic Switch: Apple Watch
    if (has(0x09)) return K_MEDIA;                     // AirPlay target
    if (has(0x0E)) return K_PHONE;                     // offers Instant Hotspot: an iPhone (or an iPad with mobile data)
    if (has(0x0D)) return K_MAC_IPAD;                  // looks for a hotspot: a Mac or an iPad
    if (has(0x06)) return K_HOME;                      // HomeKit
    if (has(0x02)) return K_BEACON;                    // iBeacon
    if (has(0x05) || has(0x0C) || has(0x0D) || has(0x0E) || has(0x0F) || has(0x10)) return K_APPLE_DEV;
  }
  // Microsoft Connected Devices Platform beacon: device type in the low 5 bits.
  if (a.company == 0x0006 && a.mlen >= 2 && a.mdata[0] == 0x01) {
    switch (a.mdata[1] & 0x1F) {
      case 1: return K_GAMING;                         // Xbox
      case 6: case 8: case 11: return K_PHONE;         // iPhone, Android, Windows phone
      case 7: case 16: return K_TABLET;
      case 9: case 12: case 15: return K_COMPUTER;     // Windows desktop, Linux, laptop
    }
    return K_COMPUTER;
  }
  if (a.appearance >= 64) {
    int k = fromAppearance(a.appearance);
    if (k >= 0) return k;
  }
  // Services.
  if (hasUuid(a, 0x180D) || hasUuid(a, 0x1814) || hasUuid(a, 0x1816) || hasUuid(a, 0x1818) ||
      hasUuid(a, 0x181D) || hasUuid(a, 0x1810) || hasUuid(a, 0x1808)) return K_FITNESS;
  if (hasUuid(a, 0x1812)) return K_INPUT;
  if (hasUuid(a, 0x181A) || hasUuid(a, 0xFE95) || hasUuid(a, 0xFD3D) || hasUuid(a, 0xFCD2)) return K_HOME;
  if (hasUuid(a, 0xFE2C) || hasUuid(a, 0xFDCE) || hasUuid(a, 0xFDDF)) return K_EARBUDS;   // Fast Pair, Sennheiser, Harman
  if (hasUuid(a, 0xFE07)) return K_MEDIA;              // Sonos
  if (hasUuid(a, 0x1827) || hasUuid(a, 0x1828)) return K_HOME;   // Bluetooth mesh: lights, switches
  if (hasUuid(a, 0xFEF3) || hasUuid(a, 0xFCF1)) return K_ANDROID;   // Google services, mostly Android phones
  if (hasUuid(a, 0xFD6F)) return K_PHONE;              // exposure notification
  if (hasUuid(a, 0xFEAA)) return K_BEACON;             // Eddystone
  // Names, then dropped.
  if (a.name[0]) {
    const char *n = a.name;
    // TVs and speakers first, so a JBL Flip or Bose SoundLink is a speaker, not headphones.
    if (nameHas(n, "[TV]") || nameHas(n, "TV") || nameHas(n, "Soundbar") || nameHas(n, "Speaker") ||
        nameHas(n, "Chromecast") || nameHas(n, "Roku") || nameHas(n, "BRAVIA") || nameHas(n, "Hisense") ||
        nameHas(n, "webOS") || nameHas(n, "Ambilight") || nameHas(n, "JBL Flip") || nameHas(n, "JBL Charge") ||
        nameHas(n, "JBL GO") || nameHas(n, "JBL Clip") || nameHas(n, "JBL Xtreme") || nameHas(n, "BOOM") ||
        nameHas(n, "SoundLink") || nameHas(n, "Echo ")) return K_MEDIA;   // BOOM: Ultimate Ears
    // Headphones and earbuds. WH-, WF-: Sony; ATH-: Audio-Technica; MOMENTUM: Sennheiser;
    // OpenRun: Shokz; Liberty: Anker Soundcore.
    if (nameHas(n, "Buds") || nameHas(n, "AirPods") || nameHas(n, "Beats") || nameHas(n, "WH-") ||
        nameHas(n, "WF-") || nameHas(n, "Headphone") || nameHas(n, "Jabra") || nameHas(n, "ATH-") ||
        nameHas(n, "Bose") || nameHas(n, "JBL") || nameHas(n, "MOMENTUM") || nameHas(n, "LinkBuds") ||
        nameHas(n, "Shokz") || nameHas(n, "OpenRun") || nameHas(n, "Skullcandy") || nameHas(n, "Beoplay") ||
        nameHas(n, "Nothing Ear") || nameHas(n, "Liberty") || nameHas(n, "Headset") ||
        nameHas(n, "Earbud")) return K_EARBUDS;
    if (nameHas(n, "Watch") || nameHas(n, "Band") || nameHas(n, "Fitbit") || nameHas(n, "Pebble") ||
        nameHas(n, "Forerunner") || nameHas(n, "fenix")) return K_WATCH;
    if (nameHas(n, "iPhone") || nameHas(n, "Pixel") || nameHas(n, "Galaxy") || nameHas(n, "Phone")) return K_PHONE;
    if (nameHas(n, "iPad") || nameHas(n, "Tab")) return K_TABLET;
    if (nameHas(n, "MacBook") || nameHas(n, "iMac") || nameHas(n, "LAPTOP") || nameHas(n, "DESKTOP") ||
        nameHas(n, "ThinkPad")) return K_COMPUTER;
    if (nameHas(n, "Keyboard") || nameHas(n, "Mouse") || nameHas(n, "MX ")) return K_INPUT;
    // Vehicles. lime-: Lime share bikes and scooters; MIScooter: Xiaomi; NBScooter: Segway-Ninebot.
    if (nameHas(n, "Tesla") || nameHas(n, "Car") || nameHas(n, "lime-") || nameHas(n, "Scooter") ||
        nameHas(n, "e-bike") || nameHas(n, "ebike")) return K_CAR;
    if (nameHas(n, "Bulb") || nameHas(n, "Light") || nameHas(n, "Plug") || nameHas(n, "Sensor") ||
        nameHas(n, "Thermo")) return K_HOME;
    if (nameHas(n, "Controller") || nameHas(n, "Switch") || nameHas(n, "DualSense")) return K_GAMING;
  }
  // Apple's protocol but no message we can read: 0x16 alone (the direct Wi-Fi link that AirDrop
  // and AirPlay use, from any Apple device) or 0x1C. Neither is documented anywhere public.
  if (a.company == 0x004C) return K_APPLE_OTHER;
  if (a.company >= 0) {
    uint8_t m = makerIndex(a.company);
    if (m != NO_MAKER && MAKERS[m].kind != K_UNKNOWN) return MAKERS[m].kind;
  }
  return -1;
}

static uint8_t makerOf(const Parsed &a) {
  if (a.company >= 0) return makerIndex(a.company);
  if (hasUuid(a, 0xFD5A)) return makerIndex(0x0075);
  if (hasUuid(a, 0xFEED) || hasUuid(a, 0xFEEC)) return makerIndex(0x067C);
  if (hasUuid(a, 0xFEAA) || hasUuid(a, 0xFE2C) || hasUuid(a, 0xFD6F) || hasUuid(a, 0xFEF3) || hasUuid(a, 0xFCF1))
    return makerIndex(0x00E0);
  if (hasUuid(a, 0xFE07)) return makerIndex(0x05A7);
  if (hasUuid(a, 0xFDCE)) return makerIndex(0xFFFE);
  if (hasUuid(a, 0xFE33)) return makerIndex(0xFFFD);
  if (hasUuid(a, 0xFDDF)) return makerIndex(0x0057);
  if (hasUuid(a, 0xFDEE)) return makerIndex(0x027D);
  if (hasUuid(a, 0xFE08)) return makerIndex(0x0006);
  if (hasUuid(a, 0xFE95)) return makerIndex(0x038F);
  if (hasUuid(a, 0xFD3D)) return makerIndex(0x0969);
  return NO_MAKER;
}

// ---- listening ---------------------------------------------------------------------------
struct Advert {
  uint32_t key, apple; int8_t rssi; uint8_t kind, maker, fixed; uint16_t company, uuid; char name[24]; uint8_t addr[6], addrType, conn;
  uint8_t raw[62], rawLen, advLen;                   // advert then scan response, as sent: for the unknown log
};
static QueueHandle_t adverts;
static uint32_t salt;
static volatile uint32_t heard, dropped;

static uint32_t fnv(uint32_t h, const uint8_t *p, int n) {
  for (int i = 0; i < n; i++) { h ^= p[i]; h *= 16777619u; }
  return h;
}

class Scanned : public NimBLEScanCallbacks {
  void onResult(const NimBLEAdvertisedDevice *dev) override {
    heard = heard + 1;
    const std::vector<uint8_t> &p = dev->getPayload();
    Parsed a;
    parse(p.data(), p.size(), a);
    int k = classify(a);
    Advert x;
    x.key = fnv(2166136261u ^ salt, dev->getAddress().getVal(), 6);
    x.rssi = dev->getRSSI();
    x.kind = k < 0 ? K_UNKNOWN : k;
    x.maker = makerOf(a);
    x.company = a.company < 0 ? 0xFFFF : a.company;
    x.uuid = a.nUuid ? a.uuids[0] : 0;
    if (a.company == 0x004C && a.mlen >= 1) x.uuid = 0xA000 | a.mdata[0];   // Apple: first message type
    x.apple = appleTypes(a);
    // Fixed address: public, or random static (top two bits 11). Phones use ones that change.
    const NimBLEAddress &ad = dev->getAddress();
    x.fixed = ad.getType() == BLE_ADDR_PUBLIC || (ad.getVal()[5] >> 6) == 3;
    for (int i = 0; i < 24; i++) {                    // the name, printable ASCII only
      char c = a.name[i];
      x.name[i] = !c ? 0 : (c >= 32 && c < 127) ? c : '?';
      if (!c) break;
    }
    x.name[23] = 0;
    bool readable = false;                            // no letters or digits: not a name
    for (char *c = x.name; *c; c++) readable |= isalnum((unsigned char)*c);
    if (!readable) x.name[0] = 0;
    memcpy(x.addr, ad.getVal(), 6);                   // the real address: in memory only, to ask
    x.addrType = ad.getType();
    x.conn = dev->isConnectable();
    x.rawLen = min(p.size(), sizeof x.raw);
    memcpy(x.raw, p.data(), x.rawLen);
    x.advLen = min((int)dev->getAdvLength(), (int)x.rawLen);
    if (xQueueSend(adverts, &x, 0) != pdTRUE) dropped = dropped + 1;
  }
  void onScanEnd(const NimBLEScanResults &, int) override {
    if (!asking) NimBLEDevice::getScan()->start(0, false, true);   // keep going
  }
 public:
  volatile bool asking = false;
} scanned;

// ---- devices -----------------------------------------------------------------------------
struct Device {
  uint32_t key, first, last, n, apple, tMark;
  int8_t rssi, rssiMark, rssiWas;                    // now, 5 s ago and 10 s ago: closer or farther
  uint8_t kind, maker, fixed;
  uint16_t company, uuid;
  char name[24];                                     // shown while heard; stored only in the unknown log
  uint8_t addr[6], addrType, conn;
};
enum { MAXDEV = 1500 };
static Device *dev;                                  // in PSRAM
static int nDev;

static Device *add(const Advert &x, uint32_t now) {
  Device *d = nullptr;
  for (int i = 0; i < nDev; i++)
    if (dev[i].key == x.key) { d = &dev[i]; break; }
  if (!d) {
    int i = nDev;
    if (nDev == MAXDEV) {                            // full: the one heard longest ago goes
      i = 0;
      for (int j = 1; j < nDev; j++) if (dev[j].last < dev[i].last) i = j;
    } else nDev++;
    d = &dev[i];
    *d = {};
    d->key = x.key;
    d->first = now;
    d->rssi = x.rssi;
    d->kind = K_UNKNOWN;
    d->maker = NO_MAKER;
    d->company = 0xFFFF;
    d->rssiMark = d->rssiWas = x.rssi;
    d->tMark = now;
  }
  // A device sends several kinds of advert; keep the most telling.
  auto vague = [](int k) { return k == K_UNKNOWN ? 0 : k == K_APPLE_OTHER ? 1 : 2; };   // how telling
  if (vague(x.kind) >= vague(d->kind)) d->kind = x.kind;
  if (x.maker != NO_MAKER) d->maker = x.maker;
  if (x.company != 0xFFFF) d->company = x.company;
  if (x.uuid) d->uuid = x.uuid;
  d->apple |= x.apple;
  d->fixed = x.fixed;
  memcpy(d->addr, x.addr, 6);
  d->addrType = x.addrType;
  d->conn |= x.conn;
  if (x.name[0]) memcpy(d->name, x.name, sizeof d->name);
  d->last = now;
  d->n++;
  d->rssi = (3 * d->rssi + x.rssi) / 4;
  if (now - d->tMark >= 5000) { d->rssiWas = d->rssiMark; d->rssiMark = d->rssi; d->tMark = now; }
  return d;
}

static void forgetOld(uint32_t now) {
  int j = 0;
  for (int i = 0; i < nDev; i++)
    if (now - dev[i].last < WINDOW_MS) dev[j++] = dev[i];
  nDev = j;
}

// ---- the unknown log ----------------------------------------------------------------------
// Unknown devices, one JSON object per line, on the SD card if one is in. See the top of the
// file for what is kept and when.
static const char *LOG_DIR = "/whats-around", *LOG_FILE = "/whats-around/unknown.jsonl",
                  *LOG_OLD = "/whats-around/unknown.old.jsonl";
static const uint32_t LOG_MAX = 4u << 20;          // 4 MB, then a new file
static const uint32_t LOG_AGAIN_MS = 5 * 60000;    // a changed advert: at most this often per address
static File logFile;
static bool logOn;
static uint32_t bootId, logLines;

// What has been logged this session, by address: an open-addressing table, cleared when 3/4
// full (after thousands of addresses), so a long session can't run out of room.
struct Logged { uint32_t addr, adv, at; };
enum { NLOGGED = 8192 };
static Logged *logged;                             // in PSRAM
static int nLogged;

static void startLog() {
  logged = (Logged *)ps_calloc(NLOGGED, sizeof(Logged));
  bootId = esp_random();
  // As M5Unified's own SD example mounts the card: SPI, with the board's pins.
  int cs = M5.getPin(m5::pin_name_t::sd_spi_cs);
  if (cs < 0 || !logged) return;
  SPI.begin(M5.getPin(m5::pin_name_t::sd_spi_sclk), M5.getPin(m5::pin_name_t::sd_spi_miso),
            M5.getPin(m5::pin_name_t::sd_spi_mosi), cs);
  if (!SD.begin(cs, SPI, 25000000)) { Serial.println("unknown log: no SD card"); return; }
  if (!SD.exists(LOG_DIR)) SD.mkdir(LOG_DIR);
  logFile = SD.open(LOG_FILE, FILE_APPEND);
  logOn = (bool)logFile;
  Serial.printf("unknown log: %s %s\n", LOG_FILE, logOn ? "open" : "won't open");
}

// Whether to log this advert: the first for its address, or a changed one 5 minutes on.
static bool logDue(const Advert &x, uint32_t now) {
  uint32_t a = fnv(fnv(2166136261u, x.addr, 6), &x.addrType, 1) | 1;   // 0: an empty slot
  uint32_t h = fnv(2166136261u, x.raw, x.rawLen);
  int i = a & (NLOGGED - 1);
  while (logged[i].addr && logged[i].addr != a) i = (i + 1) & (NLOGGED - 1);
  Logged &e = logged[i];
  if (e.addr) {
    if (e.adv == h || now - e.at < LOG_AGAIN_MS) return false;
  } else {
    if (nLogged >= NLOGGED * 3 / 4) {              // full: start afresh
      memset(logged, 0, NLOGGED * sizeof(Logged));
      nLogged = 0;
      return logDue(x, now);
    }
    nLogged++;
    e.addr = a;
  }
  e.adv = h;
  e.at = now;
  return true;
}

// A small JSON line builder: stops adding when full rather than overflowing.
struct Line {
  char s[1400];
  int n = 0;
  void add(const char *fmt, ...) {
    if (n >= (int)sizeof s - 1) return;
    va_list ap;
    va_start(ap, fmt);
    int k = vsnprintf(s + n, sizeof s - n, fmt, ap);
    va_end(ap);
    n = min(n + max(k, 0), (int)sizeof s - 1);
  }
  void hex(const uint8_t *p, int len) {
    add("\"");
    for (int i = 0; i < len; i++) add("%02X", p[i]);
    add("\"");
  }
  void text(const uint8_t *p, int len) {           // a JSON string: escape quotes and control bytes
    add("\"");
    for (int i = 0; i < len; i++) {
      uint8_t c = p[i];
      if (c == '"' || c == '\\') add("\\%c", c);
      else if (c >= 32 && c < 127) add("%c", c);
      else add("\\u%04X", c);
    }
    add("\"");
  }
  void uuid(const uint8_t *p, int len) {           // sent little-endian: print as written
    add("\"");
    for (int i = len - 1; i >= 0; i--) {
      add("%02X", p[i]);
      if (len == 16 && (i == 12 || i == 10 || i == 8 || i == 6)) add("-");
    }
    add("\"");
  }
};

static void logUnknown(const Advert &x, const Device &d, uint32_t now) {
  if (!logOn || !logDue(x, now)) return;
  static Line L;
  L.n = 0;
  L.add("{\"boot\":\"%08X\",\"ms\":%u", (unsigned)bootId, (unsigned)now);
  if (M5.Rtc.isEnabled()) {
    m5::rtc_datetime_t t = M5.Rtc.getDateTime();
    if (t.date.year >= 2024)
      L.add(",\"rtc\":\"%04d-%02d-%02d %02d:%02d:%02d\"", t.date.year, t.date.month, t.date.date,
            t.time.hours, t.time.minutes, t.time.seconds);
  }
  L.add(",\"addr\":\"%02X:%02X:%02X:%02X:%02X:%02X\"", x.addr[5], x.addr[4], x.addr[3], x.addr[2], x.addr[1], x.addr[0]);
  static const char *TYPES[] = {"public", "random", "public-id", "random-id"};
  L.add(",\"addr_type\":\"%s\",\"fixed\":%s,\"connectable\":%s,\"rssi\":%d", x.addrType < 4 ? TYPES[x.addrType] : "other",
        x.fixed ? "true" : "false", x.conn ? "true" : "false", x.rssi);
  if (d.maker != NO_MAKER) L.add(",\"maker\":\"%s\"", MAKERS[d.maker].name);
  L.add(",\"adv\":");
  L.hex(x.raw, x.advLen);
  L.add(",\"rsp\":");
  L.hex(x.raw + x.advLen, x.rawLen - x.advLen);
  // Each field, from the advert then the scan response: the first of each kind, but all the
  // service IDs and service data.
  bool name = false, flags = false, tx = false, ap = false, mfr = false;
  static Line u, sd;                               // service IDs and service data, added at the end
  u.n = sd.n = 0;
  u.s[0] = sd.s[0] = 0;
  for (int part = 0; part < 2; part++) {
    const uint8_t *p = x.raw + (part ? x.advLen : 0);
    int len = part ? x.rawLen - x.advLen : x.advLen;
    for (int i = 0; i + 1 < len;) {
      int n = p[i];
      if (n == 0 || i + 1 + n > len) break;
      uint8_t type = p[i + 1];
      const uint8_t *v = p + i + 2;
      int vn = n - 1;
      if ((type == 0x08 || type == 0x09) && !name) { name = true; L.add(",\"name\":"); L.text(v, vn); }
      else if (type == 0x01 && vn >= 1 && !flags) { flags = true; L.add(",\"flags\":\"%02X\"", v[0]); }
      else if (type == 0x0A && vn >= 1 && !tx) { tx = true; L.add(",\"tx_power\":%d", (int8_t)v[0]); }
      else if (type == 0x19 && vn >= 2 && !ap) { ap = true; L.add(",\"appearance\":\"%04X\"", v[0] | v[1] << 8); }
      else if (type == 0xFF && vn >= 2 && !mfr) {
        mfr = true;
        L.add(",\"mfr_id\":\"%04X\",\"mfr_data\":", v[0] | v[1] << 8);
        L.hex(v + 2, vn - 2);
      } else if (type >= 0x02 && type <= 0x07) {   // 16, 32 and 128-bit service IDs, some or all
        int w = type <= 0x03 ? 2 : type <= 0x05 ? 4 : 16;
        for (int k = 0; k + w <= vn; k += w) { if (u.n) u.add(","); u.uuid(v + k, w); }
      } else if (type == 0x16 || type == 0x20 || type == 0x21) {   // service data, 16, 32 or 128-bit
        int w = type == 0x16 ? 2 : type == 0x20 ? 4 : 16;
        if (vn >= w) {
          if (sd.n) sd.add(",");
          sd.uuid(v, w);
          sd.add(":");
          sd.hex(v + w, vn - w);
        }
      }
      i += 1 + n;
    }
  }
  if (u.n) L.add(",\"uuids\":[%s]", u.s);
  if (sd.n) L.add(",\"svc_data\":{%s}", sd.s);
  L.add("}\n");
  M5.Display.waitDMA();                            // the card shares the screen's SPI bus
  if (logFile.write((const uint8_t *)L.s, L.n) != (size_t)L.n) {
    logFile.close();
    logOn = false;                                 // card out or full: stop
    Serial.println("unknown log: write failed, stopped");
    return;
  }
  logLines++;
  if (logFile.size() >= LOG_MAX) {
    logFile.close();
    SD.remove(LOG_OLD);
    SD.rename(LOG_FILE, LOG_OLD);
    logFile = SD.open(LOG_FILE, FILE_APPEND);
    logOn = (bool)logFile;
  }
}

static bool closeOnly;
static bool counts(const Device &d) { return !closeOnly || d.rssi >= CLOSE_DBM; }

// ---- screen ------------------------------------------------------------------------------
static int W, H;
static const int TOP_H = 44, AREA_Y = 48, AREA_H = 218, BTN_Y = 272, BTN_H = 42;
static const int LIST_Y = 44, ROW_H = 21, ROWS = 8;
static M5Canvas canvas(&M5.Display);
static const int MORE = -2;
static int showing = -1;                             // kind shown in detail, -1: the summary, MORE: the rest
static uint32_t showDev;                             // device shown in detail (its key), 0: none
static uint32_t rowKey[8];                           // the devices on the rows of a kind
static int order[K_NKIND], nOrder;                     // rows on screen: kinds, or K_NKIND for "More kinds"
static int page;                                     // which ROWS of a kind's devices are shown
static bool paging;                                  // a kind with more than ROWS: "Next 8" shown

// Three buttons on a kind's list with more than ROWS, else two: 0 Back, 1 Next 8, 2 Close by.
static bool threeButtons() { return paging && showing >= 0 && !showDev; }
static const int BACK_W = 62, NEXT_W = 70;            // of three: "Close by" gets the rest
static int buttonAt(int x) {
  if (threeButtons()) return x < 9 + BACK_W ? 0 : x < 15 + BACK_W + NEXT_W ? 1 : 2;
  return x < W / 2 ? 0 : 2;
}

static void drawTop(const char *l1, const char *l2) {
  M5.Display.fillRect(0, 0, W, TOP_H, TFT_NAVY);
  M5.Display.setTextColor(TFT_WHITE, TFT_NAVY);
  M5.Display.setTextDatum(top_left);
  M5.Display.setFont(&fonts::FreeSansBold9pt7b);
  M5.Display.drawString(l1, 8, 4);
  M5.Display.setFont(&fonts::Font2);
  M5.Display.drawString(l2, 8, 25);
}

static void drawButton(int x, int w, const char *label, uint16_t bg) {
  M5.Display.fillRoundRect(x, BTN_Y, w, BTN_H, 8, bg);
  M5.Display.setTextColor(TFT_WHITE, bg);
  M5.Display.setTextDatum(middle_center);
  M5.Display.setFont(&fonts::FreeSansBold9pt7b);
  M5.Display.drawString(label, x + w / 2, BTN_Y + BTN_H / 2);
}

static void drawButtons() {
  M5.Display.fillRect(0, BTN_Y, W, H - BTN_Y, TFT_BLACK);
  const char *back = showing == -1 && !showDev ? "" : "Back", *close = closeOnly ? "Show all" : "Close by";
  uint16_t backBg = showing == -1 && !showDev ? TFT_BLACK : TFT_DARKGREY;
  if (threeButtons()) {
    drawButton(6, BACK_W, back, backBg);
    drawButton(12 + BACK_W, NEXT_W, "Next 8", TFT_DARKGREY);
    drawButton(18 + BACK_W + NEXT_W, W - 24 - BACK_W - NEXT_W, close, TFT_DARKGREY);
  } else {
    drawButton(6, W / 2 - 9, back, backBg);
    drawButton(W / 2 + 3, W / 2 - 9, close, TFT_DARKGREY);
  }
}

// One row: a coloured dot, a label, a count, and a bar scaled to the biggest count.
static void drawRow(int k, uint16_t colour, const char *label, int count, int most) {
  char s[16];
  int y = LIST_Y + k * ROW_H, my = y + (ROW_H - 2) / 2;
  int bar = most ? count * (W - 12) / most : 0;
  canvas.fillRoundRect(6, y, bar, ROW_H - 2, 3, 0x18E3);
  canvas.fillCircle(14, my, 5, colour);
  canvas.setTextDatum(middle_left);
  canvas.setTextColor(TFT_WHITE);
  canvas.drawString(label, 26, my);
  canvas.setTextDatum(middle_right);
  snprintf(s, sizeof s, "%d", count);
  canvas.drawString(s, W - 10, my);
}

// The summary, most first. If the kinds don't all fit, the last row is "More kinds", with
// their total; tapping it (rest) lists them.
static void drawSummary(uint32_t now, bool rest) {
  int byKind[K_NKIND] = {}, total = 0;
  for (int i = 0; i < nDev; i++)
    if (counts(dev[i])) byKind[dev[i].kind]++, total++;
  nOrder = 0;
  for (int k = 0; k < K_NKIND; k++) if (byKind[k]) order[nOrder++] = k;
  for (int a = 1; a < nOrder; a++)                  // most first, Unknown last
    for (int b = a; b > 0; b--) {
      int x = order[b], y = order[b - 1];
      bool before = (x != K_UNKNOWN && y == K_UNKNOWN) || (x != K_UNKNOWN && byKind[x] > byKind[y]);
      if (!before) break;
      std::swap(order[b], order[b - 1]);
    }
  int byMore = 0;
  if (rest) {                                      // the kinds that didn't fit
    int skip = ROWS - 1;
    nOrder = max(0, nOrder - skip);
    memmove(order, order + skip, nOrder * sizeof order[0]);
    if (nOrder > ROWS) nOrder = ROWS;
  } else if (nOrder > ROWS) {
    for (int k = ROWS - 1; k < nOrder; k++) byMore += byKind[order[k]];
    nOrder = ROWS;
    order[ROWS - 1] = K_NKIND;
  }
  char s[48];
  canvas.fillSprite(TFT_BLACK);
  canvas.setTextDatum(middle_center);
  canvas.setFont(&fonts::FreeSansBold12pt7b);
  canvas.setTextColor(TFT_WHITE);
  snprintf(s, sizeof s, total == 1 ? "1 device" : "%d devices", total);
  canvas.drawString(s, W / 2, 12);
  canvas.setFont(&fonts::Font2);
  canvas.setTextColor(TFT_LIGHTGREY);
  canvas.drawString(closeOnly ? "close by, in the last minute" : "heard in the last minute", W / 2, 32);
  auto count = [&](int k) { return order[k] == K_NKIND ? byMore : byKind[order[k]]; };
  int most = 0;
  for (int k = 0; k < nOrder; k++) most = max(most, count(k));
  for (int k = 0; k < nOrder; k++)
    if (order[k] == K_NKIND) drawRow(k, TFT_DARKGREY, "More kinds...", byMore, most);
    else drawRow(k, KIND_RGB[order[k]], KIND[order[k]], byKind[order[k]], most);
  if (!total) {
    canvas.setTextColor(TFT_DARKGREY);
    canvas.drawString(now < 3000 ? "Listening..." : "Nothing heard.", W / 2, 110);
  }
  canvas.pushSprite(0, AREA_Y);
}

// Cut a label down to fit a width, ending it with ".." if cut.
static void fit(char *s, int w) {
  if (canvas.textWidth(s) <= w) return;
  char t[64];
  for (int n = strlen(s); n > 0; n--) {
    s[n - 1] = 0;
    snprintf(t, sizeof t, "%s..", s);
    if (canvas.textWidth(t) <= w) break;
  }
  strcpy(s, t);
}

// A tracker with neither, such as one found only by the shared unwanted-tracker service ID
// (FCB2, which many brands send), is "Other".
// Names that are a model or serial number rather than who made it, and the brand to show
// instead in lists (the detail screen keeps the full name).
static const char *BRAND_OF[][2] = {{"ATH-", "Audio-Technica"}, {"WH-", "Sony"}, {"WF-", "Sony"},
                                    {"LinkBuds", "Sony"}, {"MOMENTUM", "Sennheiser"}, {"OpenRun", "Shokz"},
                                    {"Liberty", "Soundcore"}, {"lime-", "Lime"}, {"MIScooter", "Xiaomi"},
                                    {"NBScooter", "Segway-Ninebot"}};

static const char *brandOf(const Device &d) {
  if (d.name[0] && (d.kind == K_EARBUDS || d.kind == K_CAR))
    for (auto &b : BRAND_OF) if (!strncasecmp(d.name, b[0], strlen(b[0]))) return b[1];
  return nullptr;
}

static const char *labelOf(const Device &d) {
  if (const char *b = brandOf(d)) return b;
  if (d.name[0]) return d.name;
  if (d.maker != NO_MAKER) return MAKERS[d.maker].name;
  return d.kind == K_TRACKER ? "Other" : "No name or maker";
}

// One kind: its devices, nearest first.
// One kind's devices, nearest first, ROWS at a time: page picks which ROWS ("Next 8").
static void drawKind(int kind) {
  static int all[MAXDEV];
  int near[ROWS], n = 0, total = 0, best = -127;
  bool makers[NMAKER + 1] = {};
  for (int i = 0; i < nDev; i++) {
    const Device &d = dev[i];
    if (d.kind != kind || !counts(d)) continue;
    makers[d.maker == NO_MAKER ? NMAKER : d.maker] = true;
    best = max(best, (int)d.rssi);
    int k = total++;
    for (; k > 0 && dev[all[k - 1]].rssi < d.rssi; k--) all[k] = all[k - 1];
    all[k] = i;
  }
  if (page * ROWS >= total) page = 0;                  // past the end (or fewer now): back to the start
  for (int k = page * ROWS; k < total && n < ROWS; k++) near[n++] = all[k];
  if (paging != (total > ROWS)) { paging = total > ROWS; drawButtons(); }
  int nMakers = 0;
  for (bool m : makers) nMakers += m;
  char s[48];
  canvas.fillSprite(TFT_BLACK);
  canvas.setTextDatum(middle_center);
  canvas.setTextColor(KIND_RGB[kind]);
  canvas.setFont(&fonts::FreeSansBold9pt7b);
  canvas.drawString(KIND[kind], W / 2, 12);
  canvas.setFont(&fonts::Font2);
  canvas.setTextColor(TFT_LIGHTGREY);
  if (total > ROWS)
    snprintf(s, sizeof s, "%d-%d of %d, %d maker%s", page * ROWS + 1, page * ROWS + n, total, nMakers,
             nMakers == 1 ? "" : "s");
  else if (total) snprintf(s, sizeof s, "%d heard, %d maker%s, nearest first", total, nMakers, nMakers == 1 ? "" : "s");
  else strcpy(s, "none in the last minute");
  canvas.drawString(s, W / 2, 32);
  for (int k = 0; k < ROWS; k++) rowKey[k] = 0;
  for (int k = 0; k < n; k++) {
    const Device &d = dev[near[k]];
    rowKey[k] = d.key;
    int y = LIST_Y + k * ROW_H, my = y + (ROW_H - 2) / 2;
    int bar = constrain(d.rssi + 100, 0, 70) * (W - 12) / 70;   // -100 to -30 dBm
    canvas.fillRoundRect(6, y, bar, ROW_H - 2, 3, 0x18E3);
    canvas.fillCircle(14, my, 5, d.rssi >= CLOSE_DBM ? TFT_GREEN : TFT_DARKGREY);
    canvas.setTextDatum(middle_left);
    canvas.setTextColor(d.name[0] ? TFT_WHITE : TFT_LIGHTGREY);
    strlcpy(s, labelOf(d), sizeof s);
    fit(s, W - 26 - 66);
    canvas.drawString(s, 26, my);
    canvas.setTextDatum(middle_right);
    canvas.setTextColor(TFT_WHITE);
    snprintf(s, sizeof s, "%d dBm", d.rssi);
    canvas.drawString(s, W - 10, my);
  }
  canvas.pushSprite(0, AREA_Y);
}

static const char *appleMessage(int t) {
  switch (t) {
    case 0x02: return "iBeacon";        case 0x05: return "AirDrop";       case 0x06: return "HomeKit";
    case 0x07: return "AirPods pairing"; case 0x09: return "AirPlay";      case 0x0B: return "Watch unlock";
    case 0x0C: return "Handoff";        case 0x0D: return "Tethering";     case 0x0E: return "Hotspot";
    case 0x0F: return "Nearby Action";  case 0x10: return "Nearby Info";   case 0x12: return "Find My";
    case 0x16: return "Wi-Fi link (0x16)"; case 0x1C: return "0x1C";
  }
  return nullptr;
}

static void ago(char *s, int n, uint32_t ms) {
  uint32_t sec = ms / 1000;
  if (sec < 60) snprintf(s, n, "%u s", (unsigned)sec);
  else if (sec < 3600) snprintf(s, n, "%u min %u s", (unsigned)(sec / 60), (unsigned)(sec % 60));
  else snprintf(s, n, "%u h %u min", (unsigned)(sec / 3600), (unsigned)(sec / 60 % 60));
}

// ---- asking one device -------------------------------------------------------------------
// Only for the device on the detail screen: connect, read the standard name and device
// information, disconnect. Answers live in memory only, while that device is shown.
enum { ASK_NONE, ASK_BUSY, ASK_DONE, ASK_FAILED, ASK_CANT };
struct Asked { uint32_t key; volatile int state; char name[32], maker[32], model[32], firmware[24]; };
static Asked asked;
static uint8_t askAddr[6], askType;

static void readText(NimBLEClient *c, uint16_t svc, uint16_t chr, char *out, int n) {
  out[0] = 0;
  NimBLERemoteService *s = c->getService(NimBLEUUID(svc));
  if (!s) return;
  NimBLERemoteCharacteristic *ch = s->getCharacteristic(NimBLEUUID(chr));
  if (!ch || !ch->canRead()) return;
  std::string v = ch->readValue();
  int k = 0;
  for (char x : v) {
    if (!x || k >= n - 1) break;
    out[k++] = (x >= 32 && x < 127) ? x : '?';
  }
  out[k] = 0;
}

static void asker(void *) {
  NimBLEScan *scan = NimBLEDevice::getScan();
  scanned.asking = true;
  scan->stop();
  NimBLEClient *c = NimBLEDevice::createClient();
  c->setConnectTimeout(4000);
  bool ok = c->connect(NimBLEAddress(askAddr, askType), true, false, false);
  if (ok) {
    readText(c, 0x1800, 0x2A00, asked.name, sizeof asked.name);
    readText(c, 0x180A, 0x2A29, asked.maker, sizeof asked.maker);
    readText(c, 0x180A, 0x2A24, asked.model, sizeof asked.model);
    readText(c, 0x180A, 0x2A26, asked.firmware, sizeof asked.firmware);
    if (!asked.firmware[0]) readText(c, 0x180A, 0x2A28, asked.firmware, sizeof asked.firmware);
    c->disconnect();
  }
  NimBLEDevice::deleteClient(c);
  asked.state = ok ? ASK_DONE : ASK_FAILED;
  scanned.asking = false;
  scan->start(0, false, true);
  vTaskDelete(nullptr);
}

static void startAsking(const Device &d) {
  if (asked.state == ASK_BUSY) return;              // still asking the last one
  asked = {};
  asked.key = d.key;
  if (!d.conn) { asked.state = ASK_CANT; return; }
  memcpy(askAddr, d.addr, 6);
  askType = d.addrType;
  asked.state = ASK_BUSY;
  xTaskCreatePinnedToCore(asker, "ask", 6144, nullptr, 1, nullptr, 0);
}

// One device, in detail.
static void drawDevice(uint32_t now) {
  const Device *d = nullptr;
  for (int i = 0; i < nDev; i++) if (dev[i].key == showDev) { d = &dev[i]; break; }
  canvas.fillSprite(TFT_BLACK);
  canvas.setTextDatum(top_left);
  if (!d) {
    canvas.setFont(&fonts::Font2);
    canvas.setTextColor(TFT_LIGHTGREY);
    canvas.drawString("Gone: not heard for a minute.", 8, 8);
    canvas.pushSprite(0, AREA_Y);
    return;
  }
  char s[64], t[24];
  int y = 2;
  auto line = [&](const char *label, const char *value, uint16_t colour = TFT_WHITE) {
    canvas.setTextColor(TFT_LIGHTGREY);
    canvas.drawString(label, 8, y);
    canvas.setTextColor(colour);
    strlcpy(s, value, sizeof s);
    fit(s, W - 86);
    canvas.drawString(s, 78, y);
    y += 17;
  };
  canvas.setFont(&fonts::FreeSansBold9pt7b);
  bool got = asked.key == d->key && asked.state == ASK_DONE;
  const char *brand = brandOf(*d);                  // then the name it sends is shown as its ID
  const char *title = brand ? brand : d->name[0] ? d->name : got && asked.name[0] ? asked.name : "(sends no name)";
  canvas.setTextColor(title[0] != '(' ? TFT_WHITE : TFT_LIGHTGREY);
  strlcpy(s, title, sizeof s);
  fit(s, W - 16);
  canvas.drawString(s, 8, y);
  y += 26;
  canvas.setFont(&fonts::Font2);
  if (brand) line("ID", d->name);
  if (asked.key == d->key) {
    if (asked.state == ASK_BUSY) line("Asking", "connecting...", TFT_CYAN);
    else if (asked.state == ASK_FAILED) line("Asking", "it didn't answer", TFT_ORANGE);
    else if (asked.state == ASK_CANT) line("Asking", "takes no connections", TFT_DARKGREY);
    else if (got && !asked.name[0] && !asked.maker[0] && !asked.model[0] && !asked.firmware[0])
      line("Asking", "it told us nothing", TFT_DARKGREY);
    else if (got) {
      if (d->name[0] && asked.name[0] && strcmp(asked.name, d->name)) line("Its name", asked.name, TFT_CYAN);
      if (asked.maker[0] || asked.model[0]) {
        snprintf(s, sizeof s, "%s%s%s", asked.maker, asked.maker[0] && asked.model[0] ? " " : "", asked.model);
        line("Model", s, TFT_CYAN);
      }
      if (asked.firmware[0]) line("Firmware", asked.firmware, TFT_CYAN);
    }
  }
  line("Kind", KIND[d->kind], KIND_RGB[d->kind]);
  line("Maker", d->maker != NO_MAKER ? MAKERS[d->maker].name : d->company != 0xFFFF ? "not in my list" : "no maker ID");
  // Rough distance: about -59 dBm at 1 m, with walls and bodies in the way (path loss 2.5).
  float m = powf(10.0f, (-59 - d->rssi) / 25.0f);
  if (m < 1) snprintf(s, sizeof s, "%d dBm, under 1 m", d->rssi);
  else snprintf(s, sizeof s, "%d dBm, about %.0f m", d->rssi, m);
  line("Signal", s);
  int trend = d->rssi - d->rssiWas;
  line("Moving", now - d->first < 10000 ? "just heard" : trend >= 5 ? "getting closer" : trend <= -5 ? "moving away" : "staying put",
       trend >= 5 ? TFT_GREEN : trend <= -5 ? TFT_ORANGE : TFT_WHITE);
  ago(t, sizeof t, now - d->first);
  snprintf(s, sizeof s, "%s", t);
  line("Around", s);
  uint32_t span = max(now - d->first, (uint32_t)1000);
  snprintf(s, sizeof s, "%u, %.1f a second", (unsigned)d->n, d->n * 1000.0f / span);
  line("Adverts", s);
  line("Address", d->fixed ? "fixed (a gadget)" : "changes (private)");
  if (d->company != 0xFFFF) { snprintf(s, sizeof s, "%04X", d->company); line("Maker ID", s); }
  else if (d->uuid) { snprintf(s, sizeof s, "%04X", d->uuid); line("Service", s); }
  if (d->apple) {                                    // Apple messages, wrapped
    canvas.setTextColor(TFT_LIGHTGREY);
    canvas.drawString("Apple", 8, y);
    canvas.setTextColor(TFT_WHITE);
    int x = 78;
    for (int k = 0; k < 32; k++) {
      if (!((d->apple >> k) & 1)) continue;
      const char *a = appleMessage(k);
      if (!a) { snprintf(t, sizeof t, "0x%02X", k); a = t; }
      snprintf(s, sizeof s, x == 78 ? "%s" : ", %s", a);
      int w = canvas.textWidth(s);
      if (x + w > W - 6 && x > 78) { y += 16; x = 78; snprintf(s, sizeof s, "%s", a); w = canvas.textWidth(s); }
      if (y > AREA_H - 16) break;
      canvas.drawString(s, x, y);
      x += w;
    }
  }
  canvas.pushSprite(0, AREA_Y);
}

static void screenshot() {
  static uint16_t row[320];
  Serial.printf("SHOT %d %d\n", W, H);
  for (int y = 0; y < H; y++) {
    M5.Display.readRect(0, y, W, 1, row);
    Serial.write((const uint8_t *)row, W * 2);
  }
  Serial.flush();
}

// ---- serial ------------------------------------------------------------------------------
static void printCounts() {
  int byKind[K_NKIND] = {};
  for (int i = 0; i < nDev; i++) byKind[dev[i].kind]++;
  Serial.printf("--- %d devices in the last minute, %u adverts heard, %u dropped\n", nDev,
                (unsigned)heard, (unsigned)dropped);
  if (logOn) Serial.printf("  unknown log: %u lines this session\n", (unsigned)logLines);
  for (int k = 0; k < K_NKIND; k++)
    if (byKind[k]) Serial.printf("  %-22s %d\n", KIND[k], byKind[k]);
}

// The unsorted devices' maker and first service IDs: what to teach the classifier next.
static void printUnknown() {
  Serial.println("--- unknown devices: maker ID, service ID (Apple: A0 + message type), dBm");
  for (int i = 0; i < nDev; i++) {
    const Device &d = dev[i];
    if (d.kind != K_UNKNOWN) continue;
    Serial.printf("  %04X %-12s %04X %4d\n", d.company, d.company == 0xFFFF ? "-" : makerName(d.maker),
                  d.uuid, d.rssi);
  }
}

// How long addresses live, by kind: a check on how far the counts can be trusted.
static void printAges(uint32_t now) {
  Serial.println("--- kind: devices, heard once, alive >= 10 s, >= 30 s");
  for (int k = 0; k < K_NKIND; k++) {
    int n = 0, once = 0, a10 = 0, a30 = 0;
    for (int i = 0; i < nDev; i++) {
      const Device &d = dev[i];
      if (d.kind != k) continue;
      n++;
      once += d.n == 1;
      a10 += d.last - d.first >= 10000;
      a30 += d.last - d.first >= 30000;
    }
    if (n) Serial.printf("  %-22s %4d %4d %4d %4d\n", KIND[k], n, once, a10, a30);
  }
}

// Each Apple message type heard: how many devices send it, which other types the same
// devices send (in the same advert or another), and what they were sorted as.
static void printApple() {
  uint32_t seen = 0;
  for (int i = 0; i < nDev; i++) seen |= dev[i].apple;
  for (int t = 0; t < 32; t++) {
    if (!((seen >> t) & 1)) continue;
    int n = 0, with[32] = {}, byKind[K_NKIND] = {};
    for (int i = 0; i < nDev; i++) {
      const Device &d = dev[i];
      if (!((d.apple >> t) & 1)) continue;
      n++;
      byKind[d.kind]++;
      for (int k = 0; k < 32; k++) if (k != t && ((d.apple >> k) & 1)) with[k]++;
    }
    const char *name = appleMessage(t);
    Serial.printf("--- Apple type 0x%02X%s%s: %d devices\n  also sent:", t, name ? ", " : "", name ? name : "", n);
    for (int k = 0; k < 32; k++) if (with[k]) Serial.printf(" 0x%02X x%d", k, with[k]);
    Serial.print("\n  sorted as:");
    for (int k = 0; k < K_NKIND; k++) if (byKind[k]) Serial.printf(" %s x%d,", KIND[k], byKind[k]);
    Serial.println();
  }
}

static int fakeX = -1, fakeY = -1;
static bool logging;
static bool clicked(int &x, int &y) {
  static char line[24];
  static int len;
  while (Serial.available()) {
    char c = Serial.read();
    if (c == '\n' || c == '\r') {
      line[len] = 0;
      if (!strcmp(line, "shot")) screenshot();
      if (!strcmp(line, "log")) logging = !logging;
      if (!strcmp(line, "unknown")) printUnknown();
      if (!strcmp(line, "ages")) printAges(millis());
      if (!strcmp(line, "apple")) printApple();
      if (!strncmp(line, "tap ", 4)) sscanf(line + 4, "%d %d", &fakeX, &fakeY);
      len = 0;
    } else if (len < 23) line[len++] = c;
  }
  M5.update();
  if (fakeX >= 0) { x = fakeX; y = fakeY; fakeX = -1; return true; }
  auto t = M5.Touch.getDetail();
  if (!t.wasClicked()) return false;
  x = t.x;
  y = t.y;
  return true;
}

static void showSummary() {
  showing = -1;
  paging = false;
  page = 0;
  showDev = 0;
  if (asked.state != ASK_BUSY) asked = {};
  drawTop("What's around me", logOn ? "Listening only. Unknowns logged to SD." : "Listening only. Nothing is kept.");
  drawButtons();
}

// ---- main ----------------------------------------------------------------------------------
void setup() {
  M5.begin();
  Serial.begin(115200);
  M5.Display.setRotation(1);
  W = M5.Display.width();
  H = M5.Display.height();
  M5.Display.fillScreen(TFT_BLACK);
  canvas.setPsram(true);
  canvas.createSprite(W, AREA_H);
  dev = (Device *)ps_malloc(MAXDEV * sizeof(Device));
  salt = esp_random() | 1;                         // new each start: nothing to link up later
  adverts = xQueueCreate(256, sizeof(Advert));
  startLog();
  NimBLEDevice::init("");
  NimBLEScan *scan = NimBLEDevice::getScan();
  scan->setScanCallbacks(&scanned, true);           // every advert, not just the first
  scan->setActiveScan(false);                       // passive: never asks anything back
  scan->setInterval(100);
  scan->setWindow(100);
  scan->start(0, false, true);
  showSummary();
}

void loop() {
  uint32_t now = millis();
  static uint32_t lastDraw, lastLog, lastFlush;
  static Advert x;
  while (xQueueReceive(adverts, &x, 0)) {
    Device *d = add(x, now);
    if (d->kind == K_UNKNOWN) logUnknown(x, *d, now);
  }
  if (logOn && now - lastFlush >= 5000) { lastFlush = now; M5.Display.waitDMA(); logFile.flush(); }
  int cx, cy;
  if (clicked(cx, cy)) {
    if (cy >= BTN_Y && buttonAt(cx) == 2) { closeOnly = !closeOnly; page = 0; drawButtons(); }
    else if (cy >= BTN_Y && buttonAt(cx) == 1) page++;                 // Next 8: drawKind wraps at the end
    else if (cy >= BTN_Y && showDev) { showDev = 0; if (asked.state != ASK_BUSY) asked = {}; drawTop("What's around me", "Nearest first. Tap one for detail."); drawButtons(); }
    else if (cy >= BTN_Y && showing != -1) showSummary();
    else if (showing >= 0 && !showDev && cy >= AREA_Y + LIST_Y && cy < BTN_Y) {
      int k = (cy - AREA_Y - LIST_Y) / ROW_H;
      if (k < ROWS && rowKey[k]) {
        showDev = rowKey[k];
        for (int i = 0; i < nDev; i++) if (dev[i].key == showDev) { startAsking(dev[i]); break; }
        drawTop("What's around me", "Asking this device only.");
        drawButtons();
      }
    }
    else if (showing < 0 && cy >= AREA_Y + LIST_Y && cy < BTN_Y) {
      int k = (cy - AREA_Y - LIST_Y) / ROW_H;
      if (k < nOrder) {
        showing = order[k] == K_NKIND ? MORE : order[k];
        page = 0;
        drawTop("What's around me", showing == MORE ? "The smaller kinds." : "Nearest first. Tap one for detail.");
        drawButtons();
      }
    }
    lastDraw = 0;
  }
  if (now - lastDraw >= 1000) {
    lastDraw = now;
    forgetOld(now);
    if (showDev) drawDevice(now); else if (showing >= 0) drawKind(showing); else drawSummary(now, showing == MORE);
  }
  if (logging && now - lastLog >= 5000) { lastLog = now; printCounts(); }
  delay(2);
}

// What's around me, on the M5Stack CoreS3 / CoreS3 SE: listens to Bluetooth Low Energy and
// sorts everything nearby by kind (phones, computers, watches, earbuds, trackers, TVs...)
// and maker, as a live count. It scans passively and sends nothing.
//
// Most Bluetooth devices advertise several times a second, and an advert says more than you
// might think. In order of trust:
//   - Trackers: Apple Find My, SmartTag, Tile, Google Find My Device and Chipolo shapes, as
//     in the tracker detector, and DULT (service FCB2), Apple and Google's unwanted-tracker
//     standard.
//   - Apple Continuity (maker data 0x004C): the type byte says what it is about. Proximity
//     pairing (0x07) comes from AirPods and Beats, AirPlay (0x09) from Apple TVs, HomePods
//     and Macs, and Nearby Info, Handoff, AirDrop and others from iPhones, iPads and Macs.
//   - Microsoft (0x0006): Windows PCs, Xbox and phones with Phone Link say their device type.
//   - Appearance (AD type 0x19): a standard field that says what the device is.
//   - Service IDs: heart rate, cycling and scale services are fitness kit, HID is a keyboard
//     or mouse, Xiaomi, SwitchBot and BTHome are home sensors, Google Fast Pair is earbuds.
//   - Names: some devices send a name, such as "[TV] Samsung" or "WH-1000XM4". Names are used
//     to sort the device, then dropped: never shown, kept or logged, as they often contain a
//     person's name.
//   - The maker ID alone, for makers that make one kind of thing (Garmin, Bose, Logitech).
// Apple adverts with no message we can read are "Apple, other". Anything else is "Unknown",
// with its maker if the advert has one.
//
// Phones and computers change their Bluetooth address every 15 minutes or so, so devices are
// counted over the last minute: one device can briefly count twice when it changes.
// Addresses are scrambled with a random number picked at each start, and nothing is stored.
//
// Serial: "log" prints the counts every 5 s; "unknown" lists the maker and service IDs of
// unsorted devices; "ages" shows how long addresses live, by kind; "apple" studies Apple's
// undocumented 0x16 and 0x1C messages; "shot" saves the screen; "tap X Y" touches it.
#include <M5Unified.h>
#include <NimBLEDevice.h>
#include "esp_random.h"
#include <ctype.h>

static const uint32_t WINDOW_MS = 60000;           // devices heard in the last minute
static const int CLOSE_DBM = -70;                  // "close by": about the same room

// ---- kinds and makers --------------------------------------------------------------------
enum Kind : uint8_t {
  K_PHONE, K_APPLE_DEV, K_ANDROID, K_COMPUTER, K_TABLET, K_WATCH, K_EARBUDS, K_TRACKER, K_MEDIA, K_FITNESS, K_HOME, K_INPUT,
  K_BEACON, K_CAR, K_GAMING, K_APPLE_OTHER, K_UNKNOWN, K_NKIND
};
static const char *KIND[] = {"Phones", "iPhone, iPad or Mac", "Android or Google", "Computers", "Tablets", "Watches",
                             "Earbuds, headphones", "Trackers", "TVs and speakers", "Fitness",
                             "Home sensors, lights", "Keyboards, mice", "Beacons", "Cars",
                             "Games", "Apple, other", "Unknown"};
static const uint16_t KIND_RGB[] = {0x05FF, 0xC618, 0x3666, 0x07E0, 0x2E8B, 0xFFE0, 0xF81F, 0xF800,
                                    0xFD20, 0xFB2C, 0x87F0, 0x8C9F, 0x7BEF, 0xA145, 0x5D1C, 0x8410, 0x4208};

struct Maker { uint16_t id; const char *name; Kind kind; };   // kind: K_UNKNOWN if it makes many
static const Maker MAKERS[] = {
  {0x004C, "Apple", K_UNKNOWN},      {0x0006, "Microsoft", K_UNKNOWN}, {0x0075, "Samsung", K_UNKNOWN},
  {0x00E0, "Google", K_UNKNOWN},     {0x0087, "Garmin", K_WATCH},      {0x006B, "Polar", K_FITNESS},
  {0x009E, "Bose", K_EARBUDS},       {0x012D, "Sony", K_UNKNOWN},      {0x0057, "Harman", K_EARBUDS},
  {0x01DA, "Logitech", K_INPUT},     {0x00C4, "LG", K_UNKNOWN},        {0x027D, "Huawei", K_UNKNOWN},
  {0x0171, "Amazon", K_UNKNOWN},     {0x038F, "Xiaomi", K_UNKNOWN},    {0x0499, "Ruuvi", K_HOME},
  {0x0969, "SwitchBot", K_HOME},     {0xEC88, "Govee", K_HOME},        {0x0059, "Nordic", K_UNKNOWN},
  {0x02E5, "Espressif", K_UNKNOWN},  {0x000F, "Broadcom", K_UNKNOWN},  {0x000A, "Qualcomm", K_UNKNOWN},
  {0x05A7, "Sonos", K_MEDIA},        {0x08AA, "DJI", K_UNKNOWN},       {0xFFFE, "Sennheiser", K_EARBUDS},   // 0xFFFE: not a company ID, so only its service ID (FDCE) finds it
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
    if (nameHas(n, "[TV]") || nameHas(n, "TV") || nameHas(n, "Soundbar") || nameHas(n, "Speaker") ||
        nameHas(n, "Chromecast") || nameHas(n, "Roku")) return K_MEDIA;
    if (nameHas(n, "Buds") || nameHas(n, "AirPods") || nameHas(n, "Beats") || nameHas(n, "WH-") ||
        nameHas(n, "WF-") || nameHas(n, "Headphone") || nameHas(n, "Jabra")) return K_EARBUDS;
    if (nameHas(n, "Watch") || nameHas(n, "Band") || nameHas(n, "Fitbit") || nameHas(n, "Pebble") ||
        nameHas(n, "Forerunner") || nameHas(n, "fenix")) return K_WATCH;
    if (nameHas(n, "iPhone") || nameHas(n, "Pixel") || nameHas(n, "Galaxy") || nameHas(n, "Phone")) return K_PHONE;
    if (nameHas(n, "iPad") || nameHas(n, "Tab")) return K_TABLET;
    if (nameHas(n, "MacBook") || nameHas(n, "iMac") || nameHas(n, "LAPTOP") || nameHas(n, "DESKTOP") ||
        nameHas(n, "ThinkPad")) return K_COMPUTER;
    if (nameHas(n, "Keyboard") || nameHas(n, "Mouse") || nameHas(n, "MX ")) return K_INPUT;
    if (nameHas(n, "Tesla") || nameHas(n, "Car")) return K_CAR;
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
  if (hasUuid(a, 0xFEAA) || hasUuid(a, 0xFE2C) || hasUuid(a, 0xFD6F) || hasUuid(a, 0xFEF3) || hasUuid(a, 0xFCF1))
    return makerIndex(0x00E0);
  if (hasUuid(a, 0xFE07)) return makerIndex(0x05A7);
  if (hasUuid(a, 0xFDCE)) return makerIndex(0xFFFE);
  if (hasUuid(a, 0xFDDF)) return makerIndex(0x0057);
  if (hasUuid(a, 0xFDEE)) return makerIndex(0x027D);
  if (hasUuid(a, 0xFE08)) return makerIndex(0x0006);
  if (hasUuid(a, 0xFE95)) return makerIndex(0x038F);
  if (hasUuid(a, 0xFD3D)) return makerIndex(0x0969);
  return NO_MAKER;
}

// ---- listening ---------------------------------------------------------------------------
struct Advert { uint32_t key, apple; int8_t rssi; uint8_t kind, maker, rawLen; uint16_t company, uuid; uint8_t raw[31]; };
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
    x.rawLen = 0;
    if (x.apple & (1u << 0x16 | 1u << 0x1C)) {          // undocumented types: keep the advert to study
      x.rawLen = min((int)p.size(), 31);
      memcpy(x.raw, p.data(), x.rawLen);
    }
    if (xQueueSend(adverts, &x, 0) != pdTRUE) dropped = dropped + 1;
  }
  void onScanEnd(const NimBLEScanResults &, int) override {
    NimBLEDevice::getScan()->start(0, false, true);   // keep going
  }
} scanned;

// ---- devices -----------------------------------------------------------------------------
struct Device { uint32_t key, first, last, n, apple; int8_t rssi; uint8_t kind, maker, rawLen; uint16_t company, uuid; uint8_t raw[31]; };
enum { MAXDEV = 1500 };
static Device *dev;                                  // in PSRAM
static int nDev;

static void add(const Advert &x, uint32_t now) {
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
  }
  // A device sends several kinds of advert; keep the most telling.
  auto vague = [](int k) { return k == K_UNKNOWN ? 0 : k == K_APPLE_OTHER ? 1 : 2; };   // how telling
  if (vague(x.kind) >= vague(d->kind)) d->kind = x.kind;
  if (x.maker != NO_MAKER) d->maker = x.maker;
  if (x.company != 0xFFFF) d->company = x.company;
  if (x.uuid) d->uuid = x.uuid;
  d->apple |= x.apple;
  if (x.rawLen && !d->rawLen) { d->rawLen = x.rawLen; memcpy(d->raw, x.raw, x.rawLen); }
  d->last = now;
  d->n++;
  d->rssi = (3 * d->rssi + x.rssi) / 4;
}

static void forgetOld(uint32_t now) {
  int j = 0;
  for (int i = 0; i < nDev; i++)
    if (now - dev[i].last < WINDOW_MS) dev[j++] = dev[i];
  nDev = j;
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
static int order[K_NKIND], nOrder;                     // rows on screen: kinds, or K_NKIND for "More kinds"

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
  drawButton(6, W / 2 - 9, showing == -1 ? "" : "Back", showing == -1 ? TFT_BLACK : TFT_DARKGREY);
  drawButton(W / 2 + 3, W / 2 - 9, closeOnly ? "Close by" : "All", closeOnly ? TFT_BLUE : TFT_DARKGREY);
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

// One kind: its makers, and how close the nearest one is.
static void drawKind(int kind) {
  int byMaker[NMAKER + 1] = {}, total = 0, best = -127;
  for (int i = 0; i < nDev; i++) {
    const Device &d = dev[i];
    if (d.kind != kind || !counts(d)) continue;
    byMaker[d.maker == NO_MAKER ? NMAKER : d.maker]++;
    total++;
    best = max(best, (int)d.rssi);
  }
  int ord[NMAKER + 1], n = 0;
  for (int m = 0; m <= NMAKER; m++) if (byMaker[m]) ord[n++] = m;
  for (int a = 1; a < n; a++)
    for (int b = a; b > 0 && byMaker[ord[b]] > byMaker[ord[b - 1]]; b--) std::swap(ord[b], ord[b - 1]);
  if (n > ROWS) n = ROWS;
  char s[48];
  canvas.fillSprite(TFT_BLACK);
  canvas.setTextDatum(middle_center);
  canvas.setFont(&fonts::FreeSansBold12pt7b);
  canvas.setTextColor(KIND_RGB[kind]);
  canvas.setFont(&fonts::FreeSansBold9pt7b);
  canvas.drawString(KIND[kind], W / 2, 12);
  canvas.setFont(&fonts::Font2);
  canvas.setTextColor(TFT_LIGHTGREY);
  if (total) snprintf(s, sizeof s, "%d heard, nearest %d dBm", total, best);
  else strcpy(s, "none in the last minute");
  canvas.drawString(s, W / 2, 32);
  int most = n ? byMaker[ord[0]] : 0;
  for (int k = 0; k < n; k++)
    drawRow(k, KIND_RGB[kind], ord[k] == NMAKER ? "No maker ID" : MAKERS[ord[k]].name, byMaker[ord[k]], most);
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

// Apple's undocumented message types 0x16 and 0x1C: which known types the same devices send
// (in the same advert or another), what they were sorted as, and some raw adverts.
static void printApple() {
  for (int t : {0x16, 0x1C}) {
    int n = 0, with[32] = {}, byKind[K_NKIND] = {}, shownRaw = 0;
    for (int i = 0; i < nDev; i++) {
      const Device &d = dev[i];
      if (!((d.apple >> t) & 1)) continue;
      n++;
      byKind[d.kind]++;
      for (int k = 0; k < 32; k++) if (k != t && ((d.apple >> k) & 1)) with[k]++;
    }
    Serial.printf("--- Apple type 0x%02X: %d devices\n  also sent:", t, n);
    for (int k = 0; k < 32; k++) if (with[k]) Serial.printf(" 0x%02X x%d", k, with[k]);
    Serial.print("\n  sorted as:");
    for (int k = 0; k < K_NKIND; k++) if (byKind[k]) Serial.printf(" %s x%d,", KIND[k], byKind[k]);
    Serial.println();
    for (int i = 0; i < nDev && shownRaw < 8; i++) {
      const Device &d = dev[i];
      if (!((d.apple >> t) & 1) || !d.rawLen) continue;
      Serial.printf("  %4d dBm ", d.rssi);
      for (int k = 0; k < d.rawLen; k++) Serial.printf("%02X", d.raw[k]);
      Serial.println();
      shownRaw++;
    }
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
  drawTop("What's around me", "Listening only. Nothing is kept.");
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
  static uint32_t lastDraw, lastLog;
  Advert x;
  while (xQueueReceive(adverts, &x, 0)) add(x, now);
  int cx, cy;
  if (clicked(cx, cy)) {
    if (cy >= BTN_Y && cx >= W / 2) { closeOnly = !closeOnly; drawButtons(); }
    else if (cy >= BTN_Y && showing != -1) showSummary();
    else if (showing < 0 && cy >= AREA_Y + LIST_Y && cy < BTN_Y) {
      int k = (cy - AREA_Y - LIST_Y) / ROW_H;
      if (k < nOrder) {
        showing = order[k] == K_NKIND ? MORE : order[k];
        drawTop("What's around me", showing == MORE ? "The smaller kinds." : "Makers of this kind.");
        drawButtons();
      }
    }
    lastDraw = 0;
  }
  if (now - lastDraw >= 1000) {
    lastDraw = now;
    forgetOld(now);
    if (showing >= 0) drawKind(showing); else drawSummary(now, showing == MORE);
  }
  if (logging && now - lastLog >= 5000) { lastLog = now; printCounts(); }
  delay(2);
}

// Sorting a Bluetooth advert: kinds, makers, reading the advert and deciding its kind.
// Kept apart from the app so tools/replay.cpp can run it on a computer over a log of
// unknown devices, to check new rules against real adverts.
#pragma once
#include <stdint.h>
#include <string.h>
#include <ctype.h>

// ---- kinds and makers --------------------------------------------------------------------
enum Kind : uint8_t {
  K_PHONE, K_APPLE_DEV, K_MAC_IPAD, K_ANDROID, K_COMPUTER, K_TABLET, K_WATCH, K_EARBUDS, K_TRACKER, K_MEDIA, K_FITNESS, K_HOME, K_INPUT,
  K_BEACON, K_CAR, K_GAMING, K_PAY, K_PRINTER, K_CAMERA, K_APPLE_OTHER, K_UNKNOWN, K_NKIND
};
static const char *KIND[] = {"Phones", "iPhone, iPad or Mac", "Mac or iPad", "Android or Google", "Computers", "Tablets", "Watches",
                             "Earbuds, headphones", "Trackers", "TVs and speakers", "Fitness, health",
                             "Home appliances", "Keyboards, mice", "Beacons", "Vehicles",
                             "Games", "Card readers, tills", "Printers", "Cameras", "Apple, other", "Unknown"};
static const uint16_t KIND_RGB[] = {0x05FF, 0xC618, 0x9CDF, 0x3666, 0x07E0, 0x2E8B, 0xFFE0, 0xF81F, 0xF800,
                                    0xFD20, 0xFB2C, 0x87F0, 0x8C9F, 0x7BEF, 0xA145, 0x5D1C, 0x05B0, 0xDDB0, 0xFE19, 0x8410, 0x4208};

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
  {0xFFFC, "BYD", K_CAR},              // no company ID: by its service ID, "BYD AUTO" in ASCII
  {0x03C3, "Casambi", K_HOME},     {0x0819, "Hunter Douglas", K_HOME}, {0x0A12, "Dyson", K_HOME},
  {0x06A8, "Midea", K_HOME},       {0x06D0, "Etekcity", K_HOME},
  {0x02E1, "Victron Energy", K_HOME}, {0x06C1, "Alarm.com", K_HOME}, {0x1142, "Eight Sleep", K_HOME},   // solar and batteries; alarms; mattresses
  {0x07C9, "Skullcandy", K_EARBUDS},   {0x020E, "Omron", K_FITNESS},    // blood pressure and other health monitors
  {0xFC2C, "Verkada", K_HOME},         {0xFFF9, "JM Zengge", K_HOME},   // cameras and door locks; light controllers, by address
  {0x022B, "Tesla", K_CAR},            {0xFFF5, "Spotify", K_UNKNOWN},   // the app, by its service ID
  {0xFFF4, "Digital car key", K_CAR},  {0xFFF3, "Airoha", K_EARBUDS},    // a standard, not a maker; an earbud chip
  {0x02AB, "BBPOS", K_PAY},            {0x0AEB, "Square", K_PAY},        {0xFFF6, "Shanghai Sunmi", K_PAY},   // Sunmi: tills, by address
  {0x0055, "Plantronics", K_EARBUDS},  {0x0BA3, "Sonova Consumer Hearing", K_EARBUDS},   // Sonova: Sennheiser's headphones
  {0xFFF2, "Tozo", K_EARBUDS},         {0x0CAC, "Shenzhen Shokz", K_EARBUDS},
  {0x065A, "Marshall Group", K_MEDIA}, {0x0B9E, "Audio Partnership", K_MEDIA},   // Cambridge Audio
  {0xFFF1, "GE Appliances", K_HOME},   {0x0B27, "Lumi United Technology", K_HOME},   // Lumi: Aqara
  {0xFFF0, "Hangzhou Ezviz", K_HOME},  {0x03C1, "Ember Technologies", K_HOME},   // cameras; heated mugs
  {0x0553, "Nintendo", K_GAMING},      {0x02B2, "Oura Health", K_FITNESS},
  {0x0933, "SRAM", K_FITNESS},         {0x0157, "Anhui Huami", K_WATCH},          // bike parts; Amazfit
  // Names match on their first words, so these two keep HP Tuners (car tuning) and Hewlett
  // Packard Enterprise (servers) from counting as HP's printers.
  {0x0DA4, "HP Tuners", K_CAR},        {0x011B, "Hewlett Packard Enterprise", K_UNKNOWN},
  {0x0065, "HP", K_PRINTER},           {0xFFEF, "Hewlett Packard", K_PRINTER},
  {0x0040, "Seiko Epson", K_PRINTER},
  {0xFFF8, "Escea", K_HOME},           {0xFFF7, "Respironics", K_FITNESS},   // gas fireplaces; sleep apnoea machines: both by address
  {0xFFFB, "Signify", K_HOME},     {0xFFFA, "Tuya", K_HOME},        // by service IDs FE0F, FD50
};
static const int NMAKER = sizeof MAKERS / sizeof MAKERS[0];
static const uint8_t NO_MAKER = 0xFF;

static uint8_t makerIndex(uint16_t id) {
  for (int i = 0; i < NMAKER; i++) if (MAKERS[i].id == id) return i;
  return NO_MAKER;
}
static inline const char *makerName(uint8_t m) { return m == NO_MAKER ? "no maker ID" : MAKERS[m].name; }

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
  bool byd = false;                      // BYD's 128-bit service ID: "BYD AUTO" in ASCII
  bool canonCamera = false;              // the 128-bit service IDs Canon's EOS cameras use
  bool airoha = false;                   // Airoha's 128-bit service ID: it spells "AirohaBLE"
  bool spotify = false;                  // the Spotify app's 128-bit service ID, from the device it runs on
  bool dyson = false;                    // Dyson's 128-bit service ID, sent with and without its company ID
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
    } else if ((type == 0x06 || type == 0x07) && dn >= 16) {
      static const uint8_t BYD[16] = {0x9E, 0xCA, 0xDC, 0x24, 0x0E, 0xE5, 0xA9, 0xE0,
                                      0x4F, 0x54, 0x55, 0x41, 0x20, 0x44, 0x59, 0x42};
      static const uint8_t DYSON[16] = {0xA4, 0xD0, 0x87, 0xA7, 0xB4, 0xD1, 0x79, 0x89,
                                        0x2D, 0x45, 0x37, 0x1C, 0x10, 0x00, 0xD1, 0x2D};
      static const uint8_t CANON[12] = {0x21, 0xA8, 0xFF, 0x2F, 0x49, 0xD8, 0x00, 0x00, 0x00, 0x10, 0x00, 0x00};   // the part they share
      static const uint8_t AIROHA[16] = {0x45, 0x4C, 0x42, 0x61, 0x68, 0x6F, 0x72, 0x69,
                                         0x41, 0x03, 0xAB, 0x2D, 0x4D, 0x49, 0x52, 0x50};
      static const uint8_t SPOTIFY[16] = {0x24, 0xE6, 0x7F, 0xA8, 0x8A, 0xB7, 0x1C, 0x8E,
                                          0x7D, 0x42, 0x3E, 0x7E, 0xCD, 0x50, 0x1D, 0x3E};
      for (int k = 0; k + 16 <= dn; k += 16) {
        if (!memcmp(d + k, SPOTIFY, 16)) a.spotify = true;
        if (!memcmp(d + k, AIROHA, 16)) a.airoha = true;
        if (!memcmp(d + k, CANON, 12)) a.canonCamera = true;
        if (!memcmp(d + k, BYD, 16)) a.byd = true;
        if (!memcmp(d + k, DYSON, 16)) a.dyson = true;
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
  if (a.spotify && !strcmp(a.name, "4")) a.name[0] = 0;   // what it calls every device: not a name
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
    if (type == 0x12 && findMy) { *findMy = a.mdata + i + 2; *findMyLen = len < a.mlen - i - 2 ? len : a.mlen - i - 2; }
    i += 2 + len;
  }
  return seen;
}

// Teslas send an iBeacon, all with the same ID, and are named S, 16 hex digits, then a letter.
static bool isTesla(const Parsed &a) {
  static const uint8_t ID[18] = {0x02, 0x15, 0x74, 0x27, 0x8B, 0xDA, 0xB6, 0x44, 0x45, 0x20,
                                 0x8F, 0x0C, 0x72, 0x0E, 0xAF, 0x05, 0x99, 0x35};
  if (a.company == 0x004C && a.mlen >= 18 && !memcmp(a.mdata, ID, 18)) return true;
  if (strlen(a.name) != 18 || a.name[0] != 'S' || !strchr("CDPR", a.name[17])) return false;
  for (int i = 1; i < 17; i++) if (!isxdigit((unsigned char)a.name[i])) return false;
  return true;
}

// A car's digital key: FFF5 is the Car Connectivity Consortium's service ID. Some are named CCC3.
static bool isCarKey(const Parsed &a) { return hasUuid(a, 0xFFF5) || !strcmp(a.name, "CCC3"); }

// Kind of device, or -1 if the advert doesn't say. isPublic: it uses its maker-assigned address.
static int classify(const Parsed &a, bool isPublic) {
  int n;
  const uint8_t *d;
  if (isTesla(a)) return K_CAR;                        // before iBeacons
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
  // Samsung TVs, from the logs: not documented, but this message only ever came from public
  // addresses, which phones don't use, and mostly repeats that address.
  if (a.company == 0x0075 && isPublic && a.mlen >= 2 && a.mdata[0] == 0x42 && a.mdata[1] == 0x04) return K_MEDIA;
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
      hasUuid(a, 0x181D) || hasUuid(a, 0x1810) || hasUuid(a, 0x1808) ||
      hasUuid(a, 0x1826)) return K_FITNESS;           // 1826: gym machines
  if (hasUuid(a, 0xFD62)) return K_WATCH;              // Fitbit
  if (hasUuid(a, 0xFE4A)) return K_FITNESS;            // Omron health monitors
  if (hasUuid(a, 0xFD3A) || hasUuid(a, 0xFD3B) || hasUuid(a, 0xFC2C)) return K_HOME;   // Verkada
  if (hasUuid(a, 0x1812)) return K_INPUT;
  if (hasUuid(a, 0x181A) || hasUuid(a, 0xFE95) || hasUuid(a, 0xFD3D) || hasUuid(a, 0xFCD2)) return K_HOME;
  if (hasUuid(a, 0xFEAF) || hasUuid(a, 0xFE0F) || hasUuid(a, 0xFD50) || hasUuid(a, 0xEC88)) return K_HOME;   // Nest, Signify (Hue), Tuya, Govee
  if (hasUuid(a, 0xA201)) return K_HOME;               // Tuya's Bluetooth kit
  if (a.byd) return K_CAR;
  if (isCarKey(a)) return K_CAR;
  if (a.airoha) return K_EARBUDS;
  if (a.canonCamera) return K_CAMERA;                  // not by maker: Canon makes printers too
  if (hasUuid(a, 0xFE2C) || hasUuid(a, 0xFDCE) || hasUuid(a, 0xFDDF)) return K_EARBUDS;   // Fast Pair, Sennheiser, Harman
  if (hasUuid(a, 0xFEBE)) return K_EARBUDS;            // Bose, as its company ID
  if (hasUuid(a, 0xFE07)) return K_MEDIA;              // Sonos
  if (hasUuid(a, 0x1827) || hasUuid(a, 0x1828)) return K_HOME;   // Bluetooth mesh: lights, switches
  if (hasUuid(a, 0xFEF3) || hasUuid(a, 0xFCF1)) return K_ANDROID;   // Google services, mostly Android phones
  if (hasUuid(a, 0xFD6F)) return K_PHONE;              // exposure notification
  if (hasUuid(a, 0xFEAA)) return K_BEACON;             // Eddystone
  // Names, then dropped.
  if (a.name[0]) {
    const char *n = a.name;
    if (nameHas(n, "Find My")) return K_TRACKER;
    // Card readers named by serial number, as Stripe lists them: WPC, BBPOS WisePad 3; STRM2, Stripe M2.
    if ((!strncmp(n, "WPC", 3) && isdigit((unsigned char)n[3])) || !strncmp(n, "STRM2", 5)) return K_PAY;
    if (!strncmp(n, "GO 3S ", 6)) return K_CAMERA;     // Insta360 GO 3S, then part of its serial number
    // TVs and speakers first, so a JBL Flip or Bose SoundLink is a speaker, not headphones.
    if (nameHas(n, "[TV]") || nameHas(n, "TV") || nameHas(n, "Soundbar") || nameHas(n, "Speaker") ||
        nameHas(n, "Chromecast") || nameHas(n, "Roku") || nameHas(n, "BRAVIA") || nameHas(n, "Hisense") ||
        nameHas(n, "webOS") || nameHas(n, "Ambilight") || nameHas(n, "JBL Flip") || nameHas(n, "JBL Charge") ||
        nameHas(n, "JBL GO") || nameHas(n, "JBL Clip") || nameHas(n, "JBL Xtreme") || nameHas(n, "BOOM") ||
        nameHas(n, "SoundLink") || nameHas(n, "Echo ") || nameHas(n, "Beolit") ||
        nameHas(n, "YamahaAV") || nameHas(n, "NAD App") || nameHas(n, "TCL S55")) return K_MEDIA;
    // BOOM: Ultimate Ears; NAD App: NAD amplifiers; TCL S55: a soundbar
    // Headphones and earbuds. WH-, WF-: Sony; ATH-: Audio-Technica; MOMENTUM: Sennheiser;
    // OpenRun: Shokz; Liberty: Anker Soundcore.
    if (nameHas(n, "Buds") || nameHas(n, "AirPods") || nameHas(n, "Beats") || nameHas(n, "WH-") ||
        nameHas(n, "WF-") || nameHas(n, "Headphone") || nameHas(n, "Jabra") || nameHas(n, "ATH-") ||
        nameHas(n, "Bose") || nameHas(n, "JBL") || nameHas(n, "MOMENTUM") || nameHas(n, "LinkBuds") ||
        nameHas(n, "Shokz") || nameHas(n, "OpenRun") || nameHas(n, "Skullcandy") || nameHas(n, "Beoplay") ||
        nameHas(n, "Nothing Ear") || nameHas(n, "Liberty") || nameHas(n, "Headset") ||
        nameHas(n, "Earbud") || nameHas(n, "TOZO") || nameHas(n, "ACCENTUM")) return K_EARBUDS;
    if (nameHas(n, "Watch") || nameHas(n, "Band") || nameHas(n, "Fitbit") || nameHas(n, "Pebble") ||
        nameHas(n, "Forerunner") || nameHas(n, "fenix")) return K_WATCH;
    if (nameHas(n, "iPhone") || nameHas(n, "Pixel") || nameHas(n, "Galaxy") || nameHas(n, "Phone")) return K_PHONE;
    if (nameHas(n, "iPad") || nameHas(n, "Tab")) return K_TABLET;
    if (nameHas(n, "MacBook") || nameHas(n, "iMac") || nameHas(n, "LAPTOP") || nameHas(n, "DESKTOP") ||
        nameHas(n, "ThinkPad")) return K_COMPUTER;
    if (nameHas(n, "Keyboard") || nameHas(n, "Mouse") || nameHas(n, "MX ")) return K_INPUT;
    if (nameHas(n, "MGI_Navigator")) return K_CAR;     // an electric golf buggy
    // Hire e-bikes, seen in Sydney: ARIO_ and HB_ (HelloRide), then a 12-digit serial.
    if (!strncmp(n, "ARIO_", 5) || !strncmp(n, "HB_", 3)) return K_CAR;
    // Vehicles. lime-: Lime share bikes and scooters; MIScooter: Xiaomi; NBScooter: Segway-Ninebot.
    // BlackVue, 70mai: dash cams; OBD: car diagnostic plugs.
    if (nameHas(n, "BYD") || nameHas(n, "BlackVue") || nameHas(n, "70mai") || nameHas(n, "OBD") ||
        nameHas(n, "FMC130") || nameHas(n, "FMC920") || !strncmp(n, "CFMOTO", 6)) return K_CAR;
    // FMC130, FMC920: Teltonika vehicle trackers; CFMOTO: motorbikes and quad bikes
    if (nameHas(n, "Tesla") || nameHas(n, "Car") || nameHas(n, "lime-") || nameHas(n, "Scooter") ||
        nameHas(n, "e-bike") || nameHas(n, "ebike")) return K_CAR;
    if (nameHas(n, "Govee") || nameHas(n, "Nanoleaf") || nameHas(n, "Haiku Fan") || nameHas(n, "RoboVac") ||
        nameHas(n, "Piston Animal") || nameHas(n, "bhyve") || nameHas(n, "TP35") ||
        nameHas(n, "VZUG") || nameHas(n, "POOL_DEVICE") || !strncmp(n, "Ring ", 5) || nameHas(n, "tcl_AC") ||
        !strncmp(n, "MZZH_", 5) || nameHas(n, "Triones") || nameHas(n, "LED_BLE") ||
        !strncmp(n, "ELK-BLE", 7) || !strncmp(n, "MELK-", 5) || !strncmp(n, "LED-", 4) || !strncmp(n, "Furbo", 5) ||
        !strcmp(n, "My Fan")) return K_HOME;
    // Ring: Amazon's doorbells; tcl_AC, MZZH: TCL and Midea air conditioners; Triones, LED_BLE, ELK-BLE,
    // MELK, LED-: LED lights; Furbo: a dog camera.
    // Piston Animal: a Dyson stick vacuum; bhyve: Orbit sprinkler timers; TP35x: ThermoPro thermometers
    if (nameHas(n, "Bulb") || nameHas(n, "Light") || nameHas(n, "Plug") || nameHas(n, "Sensor") ||
        nameHas(n, "Thermo")) return K_HOME;
    if (nameHas(n, "Controller") || nameHas(n, "Switch") || nameHas(n, "DualSense") || nameHas(n, "Quest 3") ||
        nameHas(n, "Pokemon GO")) return K_GAMING;
  }
  // Apple's protocol but no message we can read: 0x16 alone (the direct Wi-Fi link that AirDrop
  // and AirPlay use, from any Apple device) or 0x1C. Neither is documented anywhere public.
  if (a.company == 0x004C) return K_APPLE_OTHER;
  if (a.company >= 0) {
    uint8_t m = makerIndex(a.company);
    if (m != NO_MAKER && MAKERS[m].kind != K_UNKNOWN) return MAKERS[m].kind;
  }
  // Spotify is open: nearly always on a phone, if the address changes. TVs and speakers with
  // Spotify built in have fixed ones.
  if (a.spotify && !isPublic) return K_PHONE;
  return -1;
}

static uint8_t makerByRule(const Parsed &a) {
  if (isTesla(a)) return makerIndex(0x022B);           // its iBeacon carries Apple's company ID
  // Bose's maker data doesn't start with its company ID (it reads as 0x0310 or 0x0110): go by
  // its service ID FEBE.
  if (hasUuid(a, 0xFEBE)) return makerIndex(0x009E);
  // Govee lights put their own bytes before 88 EC, so their company ID varies: go by the name.
  if (nameHas(a.name, "Govee")) return makerIndex(0xEC88);
  if (a.airoha) return makerIndex(0xFFF3);             // other bytes sit where its company ID should be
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
  if (hasUuid(a, 0xFEAF)) return makerIndex(0x00E0);   // Nest
  if (hasUuid(a, 0xFE0F)) return makerIndex(0xFFFB);
  if (hasUuid(a, 0xFD50)) return makerIndex(0xFFFA);
  if (hasUuid(a, 0xEC88) || nameHas(a.name, "Govee")) return makerIndex(0xEC88);
  if (a.byd || nameHas(a.name, "BYD")) return makerIndex(0xFFFC);
  if (a.dyson) return makerIndex(0x0A12);
  if (hasUuid(a, 0xFE03) || hasUuid(a, 0xFE00)) return makerIndex(0x0171);   // Amazon
  if (hasUuid(a, 0xFD3D)) return makerIndex(0x0969);
  if (hasUuid(a, 0xA201)) return makerIndex(0xFFFA);   // Tuya
  if (isCarKey(a)) return makerIndex(0xFFF4);
  if (a.spotify) return makerIndex(0xFFF5);
  return NO_MAKER;
}

// ---- maker names beyond the app's own list ------------------------------------------------
// The Bluetooth SIG's full lists of company and member service IDs (bt_names.h, made by
// tools/make_names.py), and the IEEE address register on the SD card (oui.bin, made by the
// same tool), for devices with a public address.
#include <stdio.h>
#include <strings.h>
#include "bt_names.h"

static const char *idName(const IdName *t, int n, uint16_t id) {
  int lo = 0, hi = n - 1;
  while (lo <= hi) {
    int mid = (lo + hi) / 2;
    if (t[mid].id == id) return t[mid].name;
    if (t[mid].id < id) lo = mid + 1; else hi = mid - 1;
  }
  return nullptr;
}
static const char *btCompany(uint16_t id) { return idName(BT_COMPANIES, sizeof BT_COMPANIES / sizeof BT_COMPANIES[0], id); }
static const char *btService(uint16_t id) { return idName(BT_SERVICES, sizeof BT_SERVICES / sizeof BT_SERVICES[0], id); }

// An address register entry: the maker's name, and whether it makes radio chips or modules
// (Espressif, Telink...) rather than the product itself.
enum { OUI_REC = 32, OUI_NAME = 28 };
struct Oui { char name[OUI_NAME + 1]; uint8_t chip; };

// Looks up an address's first three bytes (as printed) in oui.bin's n sorted records.
// read(i, rec) reads record i. Returns false if the prefix isn't registered.
template <class Read>
static bool ouiFind(Read read, uint32_t n, const uint8_t pre[3], Oui &o) {
  uint8_t r[OUI_REC];
  int32_t lo = 0, hi = (int32_t)n - 1;
  while (lo <= hi) {
    int32_t mid = (lo + hi) / 2;
    if (!read(mid, r)) return false;
    int c = memcmp(r, pre, 3);
    if (c == 0) {
      memcpy(o.name, r + 4, OUI_NAME);
      o.name[OUI_NAME] = 0;
      o.chip = r[3];
      return true;
    }
    if (c < 0) lo = mid + 1; else hi = mid - 1;
  }
  return false;
}

// A maker the app knows, by a name from one of the lists ("Samsung Electronics", "Garmin
// International", "Logitech"): the name must start with the maker's. It can also give the kind.
static uint8_t makerOfName(const char *name) {
  if (!name || !name[0]) return NO_MAKER;
  for (int i = 0; i < NMAKER; i++) {
    size_t n = strlen(MAKERS[i].name);
    if (!strncasecmp(name, MAKERS[i].name, n) && !isalnum((unsigned char)name[n])) return i;
  }
  return NO_MAKER;
}

// Company ID 0x0000 (Ericsson's) and 0xFFFF are the placeholders many devices send.
static bool realCompany(int id) { return id > 0 && id < 0xFFFF; }

// The device's maker: the rules above, else a maker the app knows named by the full lists.
static uint8_t makerOf(const Parsed &a) {
  uint8_t m = makerByRule(a);
  if (m == NO_MAKER && realCompany(a.company)) m = makerOfName(btCompany(a.company));
  for (int i = 0; i < a.nUuid && m == NO_MAKER; i++) m = makerOfName(btService(a.uuids[i]));
  return m;
}

// A brand in the address register that the app knows (Logitech, Bose, Samsung...).
static uint8_t makerOfBrand(const Oui &o) { return o.chip ? NO_MAKER : makerOfName(o.name); }

// The best maker name for a device: the app's own list, the address register's brand, the
// advert's company ID, its service ID, then the maker of its radio chip. Null if none.
// Company IDs come last but one because some devices send another company's: Logitech's
// read as IBM's, Bose's as SGL Italia's.
static const char *makerLabel(uint8_t maker, uint16_t company, uint16_t uuid, const Oui &o, char *buf, int len) {
  const char *s;
  if (maker != NO_MAKER) return MAKERS[maker].name;
  if (o.name[0] && !o.chip) return o.name;
  if (realCompany(company) && (s = btCompany(company))) return s;
  if (uuid && (s = btService(uuid))) return s;
  if (o.name[0]) { snprintf(buf, len, "%s chip", o.name); return buf; }
  return nullptr;
}

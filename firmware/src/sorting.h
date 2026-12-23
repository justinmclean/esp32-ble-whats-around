// Sorting a Bluetooth advert: kinds, makers, reading the advert and deciding its kind.
// Kept apart from the app so tools/replay.cpp can run it on a computer over a log of
// unknown devices, to check new rules against real adverts.
#pragma once
#include <stdint.h>
#include <string.h>
#include <ctype.h>
#include <stdio.h>

// ---- kinds and makers --------------------------------------------------------------------
enum Kind : uint8_t {
  K_PHONE, K_APPLE_DEV, K_MAC_IPAD, K_ANDROID, K_COMPUTER, K_TABLET, K_WATCH, K_EARBUDS, K_TRACKER, K_MEDIA, K_FITNESS, K_HOME, K_INPUT,
  K_BEACON, K_CAR, K_GAMING, K_PAY, K_PRINTER, K_CAMERA,
  K_RADIO, K_GLASSES, K_DRONE, K_HACKING, K_SIGN, K_NETWORK, K_ACCESS, K_OTHER, K_APPLE_OTHER, K_UNKNOWN, K_NKIND
};
static const char *KIND[] = {"Phones", "iPhone, iPad or Mac", "Mac or iPad", "Android or Google", "Computers", "Tablets", "Watches",
                             "Earbuds, headphones", "Trackers", "TVs and speakers", "Fitness, health",
                             "Home appliances", "Keyboards, mice", "Beacons", "Vehicles",
                             "Games", "Card readers, tills", "Printers, scanners", "Cameras",
                             "Radios, mesh", "Glasses, AI recorders", "Drones", "Hacking tools", "Signs",
                             "Networking", "Door access", "Other gear", "Apple, other", "Unknown"};
static const uint16_t KIND_RGB[] = {0x05FF, 0xC618, 0x9CDF, 0x3666, 0x07E0, 0x2E8B, 0xFFE0, 0xF81F, 0xF800,
                                    0xFD20, 0xFB2C, 0x87F0, 0x8C9F, 0x7BEF, 0xA145, 0x5D1C, 0x05B0, 0xDDB0, 0xFE19,
                                    0xAFE5, 0xC59F, 0x07FF, 0xF9E7, 0xFF10, 0x54BF, 0xBC4A, 0xAD75, 0x8410, 0x4208};

#include "rules.h"
static const int NRULE = sizeof RULES / sizeof RULES[0];
static const uint16_t NO_MAKER = 0xFFFF;               // a maker is the index of the rule that names it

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
  uint8_t addr[3] = {};                  // the address's first three bytes, as printed; not from the advert
  char uuids128[2][37];                  // 128-bit service IDs, as printed
  int nUuid128 = 0;
  bool spotify = false;                  // the Spotify app's service ID, from the device it runs on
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
    } else if ((type == 0x06 || type == 0x07 || type == 0x21) && dn >= 16) {   // 21: with service data
      for (int k = 0; k + 16 <= (type == 0x21 ? 16 : dn) && a.nUuid128 < 2; k += 16) {
        char *t = a.uuids128[a.nUuid128++];                // sent backwards
        for (int b = 15; b >= 0; b--) {
          *t++ = "0123456789abcdef"[d[k + b] >> 4];
          *t++ = "0123456789abcdef"[d[k + b] & 15];
          if (b == 12 || b == 10 || b == 8 || b == 6) *t++ = '-';
        }
        *t = 0;
        if (!strncmp(a.uuids128[a.nUuid128 - 1], "3e1d50cd-7e3e-427d-", 19)) a.spotify = true;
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
  // Microsoft's Swift Pair, sent while pairing, carries the name when there's no room for it
  // elsewhere: 03, how it pairs, 80, then for 01 the classic address and class, for 02 the class.
  if (a.company == 0x0006 && !a.name[0] && a.mlen >= 3 && a.mdata[0] == 0x03 && a.mdata[2] == 0x80 && a.mdata[1] <= 2) {
    static const int AT[] = {3, 12, 6};
    int at = AT[a.mdata[1]], k = a.mlen - at;
    if (k > 23) k = 23;
    if (k > 0) { memcpy(a.name, a.mdata + at, k); a.name[k] = 0; }
  }
  if (a.spotify && !strcmp(a.name, "4")) a.name[0] = 0;   // what it calls every device: not a name
}

// Cheap firmware often skips the company ID and starts its maker data with the device's own
// address, so the first two bytes read as a company that has nothing to do with it. When the
// data starts with the whole address, either way round, drop the company. (Many real makers
// send their address later in the data, after their own ID: those stay.) addr is the address
// as printed.
static void dropOwnAddress(Parsed &a, const uint8_t addr[6]) {
  if (a.company < 0 || a.mlen < 4) return;
  const uint8_t *d = a.mdata - 2;
  bool fwd = true, back = true;
  for (int j = 0; j < 6; j++) {
    fwd = fwd && d[j] == addr[j];
    back = back && d[j] == addr[5 - j];
  }
  if (fwd || back) { a.company = -1; a.mdata = d; a.mlen += 2; }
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

// ---- the list ----------------------------------------------------------------------------
// See rules.h. from: where the text starts.
static bool globMatch(const char *p, const char *s, const char *from) {
  for (; *p; p++, s++) {
    if (*p == '~') {
      if (s != from && isalpha((unsigned char)s[-1]) && isalpha((unsigned char)*s)) return false;
      s--;                                             // takes no character
      continue;
    }
    if (*p == '*') {
      if (!p[1]) return true;
      for (;; s++) {
        if (globMatch(p + 1, s, from)) return true;
        if (!*s) return false;
      }
    }
    if (!*s || (*p == '#' ? !isdigit((unsigned char)*s) : *p != '?' && *p != tolower((unsigned char)*s))) return false;
  }
  return !*s;
}

static bool nameMatch(const char *p, const char *name) {
  if (*p != '+') return globMatch(p, name, name);
  for (const char *s = name; *s; s++) {
    if (s != name && isalnum((unsigned char)s[-1])) continue;
    int k = 1;
    while (p[k] && p[k] == tolower((unsigned char)s[k - 1])) k++;
    if (!p[k]) return true;
  }
  return false;
}

static bool dataStarts(const Parsed &a, const char *hex) {
  for (int i = 0; hex[i]; i++) {
    if (i / 2 >= a.mlen) return false;
    int v = i % 2 ? a.mdata[i / 2] & 15 : a.mdata[i / 2] >> 4;
    if ("0123456789abcdef"[v] != hex[i]) return false;
  }
  return true;
}

static bool matches(const Rule &r, const Parsed &a) {
  switch (r.clue) {
    case DATA: return a.company == r.id && dataStarts(a, r.text);
    case SERVICE: return hasUuid(a, r.id);
    case SERVICE_LONG:
      for (int i = 0; i < a.nUuid128; i++) if (globMatch(r.text, a.uuids128[i], a.uuids128[i])) return true;
      return false;
    case ADDRESS: {
      char s[7];
      snprintf(s, sizeof s, "%02x%02x%02x", a.addr[0], a.addr[1], a.addr[2]);
      return hasUuid(a, r.id) && !strcmp(r.text, s);
    }
    case NAME: return a.name[0] && nameMatch(r.text, a.name);
    case MAKER: return a.company == r.id;
    case BRAND: return false;                          // only by the registers: makerOfName()
  }
  return false;
}

// What the list says of an advert: the first kind, and the maker. A company ID names the
// maker better than a service or name does, unless the rule is SURE.
struct Found { int kind = -1; uint16_t maker = NO_MAKER; };
static Found look(const Parsed &a) {
  Found f;
  int best = 0;
  for (int i = 0; i < NRULE; i++) {
    const Rule &r = RULES[i];
    if (!matches(r, a)) continue;
    if (f.kind < 0 && r.kind != K_UNKNOWN) f.kind = r.kind;
    int rank = r.sure ? 3 : r.clue == MAKER ? 2 : 1;
    if (r.maker[0] && rank > best) { best = rank; f.maker = i; }
  }
  return f;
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

// Kind of device, or -1 if the advert doesn't say. isPublic: it uses its maker-assigned address.
// f: what the list says, used once the messages that need decoding have had their say.
static int classify(const Parsed &a, bool isPublic, const Found &f) {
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
  if (f.kind == K_TRACKER) return K_TRACKER;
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
  if (f.kind >= 0) return f.kind;
  // Apple's protocol but no message we can read: 0x16 alone (the direct Wi-Fi link that AirDrop
  // and AirPlay use, from any Apple device) or 0x1C. Neither is documented anywhere public.
  if (a.company == 0x004C) return K_APPLE_OTHER;
  // Spotify is open: nearly always on a phone, if the address changes. TVs and speakers with
  // Spotify built in have fixed ones.
  if (a.spotify) return isPublic ? K_MEDIA : K_PHONE;
  return -1;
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
  // 00:00:00 is Xerox's, but in practice it's an address whose maker's part was never set.
  if (!pre[0] && !pre[1] && !pre[2]) return false;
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
static uint16_t makerOfName(const char *name) {
  if (!name || !name[0]) return NO_MAKER;
  for (int i = 0; i < NRULE; i++) {
    if (RULES[i].clue != MAKER && RULES[i].clue != BRAND) continue;
    size_t n = strlen(RULES[i].maker);
    if (!strncasecmp(name, RULES[i].maker, n) && !isalnum((unsigned char)name[n])) return i;
  }
  return NO_MAKER;
}

// Company ID 0x0000 (Ericsson's) and 0xFFFF are the placeholders many devices send.
static bool realCompany(int id) { return id > 0 && id < 0xFFFF; }

// The device's maker: what the list says, else a maker on it named by the full registers.
static uint16_t makerOf(const Parsed &a, const Found &f) {
  uint16_t m = isTesla(a) ? makerOfName("Tesla") : f.maker;   // Tesla's iBeacon carries Apple's company ID
  if (m == NO_MAKER && realCompany(a.company)) m = makerOfName(btCompany(a.company));
  for (int i = 0; i < a.nUuid && m == NO_MAKER; i++) m = makerOfName(btService(a.uuids[i]));
  return m;
}

// A brand in the address register that the app knows (Logitech, Bose, Samsung...).
static uint16_t makerOfBrand(const Oui &o) { return o.chip ? NO_MAKER : makerOfName(o.name); }

// The best maker name for a device: the app's own list, the address register's brand, the
// advert's company ID, its service ID, then the maker of its radio chip. Null if none.
// Company IDs come last but one because some devices send another company's: Logitech's
// read as IBM's, Bose's as SGL Italia's.
static const char *makerLabel(uint16_t maker, uint16_t company, uint16_t uuid, const Oui &o, char *buf, int len) {
  const char *s;
  if (maker != NO_MAKER) return RULES[maker].maker;
  if (o.name[0] && !o.chip) return o.name;
  if (realCompany(company) && (s = btCompany(company))) return s;
  if (uuid && (s = btService(uuid))) return s;
  if (o.name[0]) { snprintf(buf, len, "%s chip", o.name); return buf; }
  return nullptr;
}

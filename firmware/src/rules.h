// How to recognise a device: the one list of names, service IDs and makers, read top to bottom.
// The first match with a kind gives the kind. To add a device, add a line to its section;
// tools/replay.cpp shows what it changes. What needs decoding (Apple's and Microsoft's
// messages, for example) is in sorting.h.
//
//   data(company ID, how its data starts, maker, kind)
//   service(ID, maker, kind)        a 16-bit ID, or a 128-bit one as text, where ? is any digit
//   address(start, ID, maker, kind) a 16-bit service ID, from an address that starts this way
//   name(pattern, kind, maker)      lower case; matches any case. * any run, ? any character,
//                                   # any digit, ~ the edge of a word (no letter on one side);
//                                   a leading + matches from the start of any word
//   maker(company ID, name, kind)   also matches a name that starts this way in the Bluetooth
//                                   and address registers; without an ID, only that
//
// K_UNKNOWN: names the maker, but says nothing of the kind. SURE: right even when the advert
// has a company ID, as these devices put other bytes there.
#pragma once

enum Clue : uint8_t { DATA, SERVICE, SERVICE_LONG, ADDRESS, NAME, MAKER, BRAND };
static const bool SURE = true;
struct Rule { Clue clue; Kind kind; bool sure; uint16_t id; const char *text, *maker; };
static constexpr Rule data(uint16_t id, const char *start, const char *m, Kind k) { return {DATA, k, true, id, start, m}; }
static constexpr Rule service(uint16_t id, const char *m, Kind k, bool sure = false) { return {SERVICE, k, sure, id, "", m}; }
static constexpr Rule service(const char *id, const char *m, Kind k, bool sure = false) { return {SERVICE_LONG, k, sure, 0, id, m}; }
static constexpr Rule address(const char *start, uint16_t id, const char *m, Kind k) { return {ADDRESS, k, false, id, start, m}; }
static constexpr Rule name(const char *p, Kind k, const char *m = "", bool sure = false) { return {NAME, k, sure, 0, p, m}; }
static constexpr Rule maker(uint16_t id, const char *m, Kind k) { return {MAKER, k, false, id, "", m}; }
static constexpr Rule maker(const char *m, Kind k) { return {BRAND, k, false, 0, "", m}; }

static constexpr Rule RULES[] = {
  // ---- data ----
  // From Fieldwatch, catalogue 170.
  data(0x1006, "534f554e445441424c45", "Soundstream", K_MEDIA),
  data(0x0059, "545552424f484d49", "Specialized Turbo", K_CAR),
  data(0x0100, "80eaca", "Aftermarket TPMS", K_CAR), data(0x0100, "81eaca", "Aftermarket TPMS", K_CAR),
  data(0x0100, "82eaca", "Aftermarket TPMS", K_CAR), data(0x0100, "83eaca", "Aftermarket TPMS", K_CAR),
  data(0x08AA, "0600", "Osmo", K_CAMERA), data(0x08AA, "1000", "Osmo", K_CAMERA),
  data(0x08AA, "1200", "Osmo", K_CAMERA), data(0x08AA, "1400", "Osmo", K_CAMERA),
  data(0x08AA, "1500", "Osmo", K_CAMERA), data(0x08AA, "1700", "Osmo", K_CAMERA),
  data(0x08AA, "1800", "Osmo", K_CAMERA), data(0x08AA, "1900", "Osmo", K_CAMERA),
  data(0x08AA, "2000", "Osmo", K_CAMERA), data(0x08AA, "2100", "Osmo", K_CAMERA),
  data(0x08AA, "2200", "Osmo", K_CAMERA), data(0x09B8, "0101", "PlayerData", K_FITNESS),
  // Oppo and OnePlus send the same format, from addresses that change: their phones.
  data(0x079A, "af30", "Oppo", K_ANDROID), data(0x072F, "af30", "OnePlus", K_ANDROID),
  // Phones that rotate their address: Samsung 02 18, Xiaomi with FDAA.
  data(0x0075, "0218", "Samsung", K_ANDROID), data(0x038F, "2d11", "Xiaomi", K_ANDROID),
  data(0x038F, "1b11", "Xiaomi", K_ANDROID), data(0x038F, "1d11", "Xiaomi", K_ANDROID),
  data(0x038F, "1c11", "Xiaomi", K_ANDROID), data(0x038F, "1f11", "Xiaomi", K_ANDROID),
  data(0x038F, "2011", "Xiaomi", K_ANDROID), data(0x038F, "2311", "Xiaomi", K_ANDROID),
  data(0x038F, "2411", "Xiaomi", K_ANDROID), data(0x038F, "2711", "Xiaomi", K_ANDROID),
  data(0x038F, "2811", "Xiaomi", K_ANDROID), data(0x038F, "2b11", "Xiaomi", K_ANDROID),
  data(0x038F, "2c11", "Xiaomi", K_ANDROID),
  data(0x012D, "0400", "Sony", K_EARBUDS),            // Sony headphones (also send Sony's FD82)
  data(0x012D, "0300", "Sony", K_CAMERA),             // Sony cameras: 03 00, protocol, 00, model code
  // iBeacon (02 15), some with the company ID byte-swapped; Princess Cruises' Ocean Medallion.
  data(0x4C00, "0215", "iBeacon", K_BEACON), data(0x0CA5, "0215", "Ocean Medallion", K_BEACON),
  data(0x0075, "4204", "Samsung TV", K_MEDIA), data(0xB5B5, "13", "EcoFlow", K_HOME),
  data(0x094F, "01", "MikroTik BLE tag", K_BEACON), data(0x089A, "01", "Teltonika EYE", K_BEACON),
  data(0x094A, "02", "Zwift controller", K_FITNESS), data(0x094A, "03", "Zwift controller", K_FITNESS),
  data(0x094A, "07", "Zwift controller", K_FITNESS), data(0x094A, "08", "Zwift controller", K_FITNESS),
  data(0x094A, "09", "Zwift controller", K_FITNESS), data(0x0723, "", "Ford", K_CAR),
  data(0x0915, "", "Honda", K_CAR), data(0x0826, "", "Hyundai", K_CAR), data(0x01AB, "", "Meta", K_UNKNOWN),
  data(0x011B, "08", "Aruba", K_NETWORK),             // Aruba Wi-Fi access point beacons
  data(0x058E, "", "Meta", K_UNKNOWN), data(0x0D53, "", "Meta", K_UNKNOWN),
  data(0x055A, "", "Sesame", K_HOME),
  // Electric scooters: letters, not a real company ID (github.com/seb5594/hass-ninebot_e_scooters-integration).
  data(0x434E, "", "Segway-Ninebot", K_CAR), data(0x424E, "", "Segway-Ninebot", K_CAR),
  // ---- end of data ----

  // ---- services ----
  // Trackers. FCB2: DULT, Apple and Google's unwanted-tracker standard.
  service(0xFD5A, "Samsung", K_TRACKER), service(0xFEED, "Tile", K_TRACKER), service(0xFEEC, "Tile", K_TRACKER),
  service(0xFE9F, "Google", K_ANDROID),                  // all zeros, from rotating addresses: phones
  service(0x1803, "", K_TRACKER),                       // Link Loss: key finders
  service(0xFE33, "Chipolo", K_TRACKER), service(0xFCB2, "", K_TRACKER),
  // Samsung Find My Mobile: FD69 from a phone or tablet in lost mode, FD59 from a SmartTag
  // not yet registered (Yu et al., USENIX Security 2024, arXiv 2210.14702).
  service(0xFD59, "Samsung", K_TRACKER), service(0xFD69, "Samsung", K_ANDROID),
  // Heart rate, running, cycling, scales, blood pressure, glucose, gym machines.
  service(0x180D, "", K_FITNESS), service(0x1814, "", K_FITNESS), service(0x1816, "", K_FITNESS),
  service(0x1818, "", K_FITNESS), service(0x181D, "", K_FITNESS), service(0x1810, "", K_FITNESS),
  service(0x1808, "", K_FITNESS), service(0x1826, "", K_FITNESS),
  service(0xFD62, "", K_WATCH),                          // Fitbit
  service(0xFE4A, "", K_FITNESS),                        // Omron health monitors
  service(0xFD3A, "", K_HOME), service(0xFD3B, "", K_HOME), service(0xFC2C, "", K_HOME),   // Verkada
  service(0x1812, "", K_INPUT),
  service(0x181A, "", K_HOME), service(0xFE95, "Xiaomi", K_HOME), service(0xFD3D, "SwitchBot", K_HOME),
  service(0xFCD2, "", K_HOME),                           // BTHome
  service(0xFEAF, "Google", K_HOME),                     // Nest
  service(0xFE0F, "Signify", K_HOME),                    // Philips Hue
  service(0xFD50, "Tuya", K_HOME), service(0xA201, "Tuya", K_HOME), service(0xEC88, "Govee", K_HOME),
  service("42594420-4155-544f-e0a9-e50e24dcca9e", "BYD", K_CAR),       // "BYD AUTO" in ASCII
  service(0xFFF5, "Digital car key", K_CAR),             // the Car Connectivity Consortium's: a standard, not a maker
  // Airoha, an earbud chip: it spells "AirohaBLE". Other bytes sit where its company ID should be.
  service("5052494d-2dab-0341-6972-6f6861424c45", "Airoha", K_EARBUDS, SURE),
  service("\?\?\?\?\?\?\?\?-0000-1000-0000-d8492fffa821", "", K_CAMERA),       // Canon's EOS cameras; it makes printers too
  service("dc405470-a351-4a59-97d8-2e2e3b207fbb", "Sony", K_EARBUDS),   // Sony headphone control (RACE)
  service("0f291746-0c80-4726-87a7-3c501fd3b4b6", "Ricoh", K_CAMERA),    // Ricoh GR and Theta cameras
  service("fea05c6a-0100-491c-b1fc-57806cdeac77", "Electro-Voice", K_MEDIA),  // EV QuickSmart speakers
  service("5857a678-87c6-11eb-8dcd-0242ac130003", "S3XY Buttons", K_CAR),     // Tesla button pad
  service("e7810a71-73ae-499d-8c15-faa9aef0c3f2", "", K_PRINTER),        // thermal and label printers
  service(0xFEF1, "CSR", K_EARBUDS),                                     // CSR audio chips
  service(0xFE2C, "Google", K_EARBUDS),                  // Fast Pair
  service(0xFDCE, "Sennheiser", K_EARBUDS), service(0xFDDF, "Harman", K_EARBUDS),
  // Bose's maker data doesn't start with its company ID: it reads as 0x0310 or 0x0110.
  service(0xFEBE, "Bose", K_EARBUDS, SURE),
  service(0xFE07, "Sonos", K_MEDIA),
  service(0x1827, "", K_HOME), service(0x1828, "", K_HOME),            // Bluetooth mesh: lights, switches
  service(0xFEF3, "Google", K_ANDROID), service(0xFCF1, "Google", K_ANDROID),   // mostly Android phones
  service(0xFD6F, "Google", K_PHONE),                    // exposure notification
  service(0xFEAA, "Google", K_BEACON),                   // Eddystone
  service(0xFDEE, "Huawei", K_PHONE),   // random addresses that change every few minutes, one payload following them
  // A maker, but of many kinds of thing.
  service(0xFE08, "Microsoft", K_UNKNOWN),
  service("2dd10010-1c37-452d-8979-d1b4a787d0a4", "Dyson", K_HOME),
  service(0xFE03, "Amazon Echo", K_MEDIA), service(0xFE00, "Amazon", K_UNKNOWN),
  // The app, not a maker: classify() makes it a phone if the address changes.
  service("3e1d50cd-7e3e-427d-8e1c-b78aa87fe624", "Spotify", K_UNKNOWN),
  service(0xFDE3, "Abbott", K_FITNESS),                  // glucose sensors
  data(0x0305, "02", "TTLock", K_HOME),                // door locks sold under many brands; not really a maker ID
  data(0x0305, "04", "TTLock", K_HOME), data(0x0305, "09", "TTLock", K_HOME),
  service("cbbfe0e\?-f7f3-4206-84e0-84cbb3d09dfc", "Android TV", K_MEDIA),
  service("11500001-6215-11ee-8c99-0242ac120002", "WHOOP", K_FITNESS),
  service("ae4a2645-916e-4d6b-8884-500b6a2e244c", "Technogym", K_FITNESS),
  service("4772911e-d07c-4617-8241-f4d10948d6ae", "Blueair", K_HOME),       // air purifiers, probably
  service("d30a7847-e12b-09a8-b04b-8e0922a9abab", "La Marzocco", K_HOME),   // coffee machines
  service("d10a7847-e12b-09a8-b04b-8e0922a9abab", "La Marzocco", K_HOME),   // the same, being set up
  service("804daa8e-ffeb-4ab3-8e75-6edd7303208d", "Fujifilm", K_CAMERA),
  service("48d60a60-f000-11e3-b42d-0002a5d5c51b", "Cel-Fi", K_NETWORK, SURE),   // mobile signal boosters
  service("1581ee61-0815-4b7c-b117-bed8758fee7c", "Square", K_PAY),         // card readers
  service(0xBE80, "Insta360", K_CAMERA, SURE),
  service("5a310100-0000-0000-0000-000000000000", "Amazfit", K_WATCH, SURE),   // probably
  service("abbaff00-e56a-484c-b832-8b17cf6cbfe8", "Fitbit", K_WATCH),
  service("00001533-1412-efde-1523-785feabcd123", "iFIT", K_FITNESS),          // ProForm and similar gym machines
  // HSP01, probably pool or spa gear: one digit off the ID AstralPool's Halo lights and chlorinators use.
  service("45000001-98b7-4e29-a03f-160174643003", "Fabtronics", K_HOME),
  service("9aa4730f-b25c-4cc3-b821-c931559fc196", "Apple", K_WATCH),   // an Apple Watch asking to be set up
  service(0xACE3, "Thinkware", K_CAR),                   // dash cams: F70PRO, Q1000 and D2K64DM all send it
  // JBD's battery monitors, inside many brands of lithium battery. FF00 alone is anyone's, and
  // so are these address starts, but together they are JBD's (github.com/patman15/aiobmsble).
  address("a2c237", 0xFF00, "Lithium battery (JBD)", K_HOME), address("a4c137", 0xFF00, "Lithium battery (JBD)", K_HOME),
  address("a5c237", 0xFF00, "Lithium battery (JBD)", K_HOME), address("a5c239", 0xFF00, "Lithium battery (JBD)", K_HOME),
  address("a5c23a", 0xFF00, "Lithium battery (JBD)", K_HOME), address("aac237", 0xFF00, "Lithium battery (JBD)", K_HOME),
  // From Fieldwatch, catalogue 170.
  service("7fc4c6d5-8fab-452a-9871-8d707c939a6f", "Acuity lighting", K_HOME),
  service(0xFD44, "Find My item", K_TRACKER), service(0xFCE0, "Aranet", K_HOME),
  service(0xFCBF, "HID or Yale access", K_ACCESS),
  service("00009800-0000-1000-8000-00177a000002", "HID or Yale access", K_ACCESS),
  service(0xFE24, "August", K_HOME),
  service("03d5d5c4-a86c-11ee-9d89-8f2089a49e7e", "Bee Pendant", K_GLASSES),
  service("f47b5e2d-4a9e-4c5a-9b3f-8e1d2c3a4b5c", "Bitchat", K_RADIO),
  service("00000001-ba2a-46c9-ae49-01b0961f68bb", "BLE KISS TNC", K_RADIO),
  service("2320ae58-8394-4652-95f7-0a872ac0958f", "Blu-PTT button", K_RADIO),
  service(0xFE21, "Bose", K_EARBUDS),
  service("7a230001-5475-a6a4-654c-8431f6ad49c4", "Brilliant Labs glasses", K_GLASSES),
  service("cd007f80-8b0b-11e6-ae22-56b6b6499611", "Cardo", K_EARBUDS),   // motorcycle intercoms
  service("cd007f83-8b0b-11e6-ae22-56b6b6499611", "Cardo", K_EARBUDS),   // the same, Bluetooth LE only
  service("2a668fa4-2902-4468-8568-3ebe69a930a0", "Cobra", K_CAR),
  service("ce060000-43e5-11e4-916c-0800200c9a66", "Concept2", K_FITNESS),
  service("6a4e3200-667b-11e3-949a-0800200c9a66", "Garmin Varia", K_FITNESS),   // bike radar tail lights
  service(0xFEBC, "Dexcom", K_FITNESS), service(0x1857, "Electronic shelf label", K_SIGN),
  service("b5e22de9-31ee-42ab-be6a-9be0837aa344", "Escort", K_CAR), service(0xFE9A, "Estimote", K_BEACON),
  service(0xFD63, "Fitbit", K_WATCH),
  service("1a3fd0e7-b1f3-ac9e-2e49-b647b2c4f8da", "Friend Pendant", K_GLASSES),
  service(0xFE1F, "Garmin", K_WATCH), service(0xFE48, "GM phone-as-key", K_CAR),
  service(0xFEFE, "GN Hearing", K_FITNESS), service(0xFEA0, "Google Cast", K_MEDIA),
  service(0xFDB3, "Audiodo", K_EARBUDS),           // personalised sound in headphones
  service(0xFEA5, "GoPro", K_CAMERA), service(0xFEA6, "GoPro", K_CAMERA),
  service("1276aaee-df5e-11e6-bf01-fe55135034f3", "goTenna", K_RADIO),
  service("f0abaaee-ebfa-f96f-28da-076c35a521db", "goTenna", K_RADIO),
  service("e0fc1000-1fb1-4168-96df-b3f057a86e01", "Haiku Fan", K_HOME),
  service(0x1854, "Hearing aid", K_FITNESS),
  service("7d74f4bd-c74a-4431-862c-cce884371592", "Hearing aid", K_FITNESS),
  service(0xFDF0, "Hearing aid", K_FITNESS), service(0xFE78, "HP", K_PRINTER),
  service(0xFCA6, "Hubble", K_BEACON), service("98bd0001-0b0e-421a-84e5-ddbf75dc6de4", "Husqvarna", K_HOME),
  service("669a9001-0008-968f-e311-6050405558b3", "Hrmann", K_HOME),
  service("00467768-6228-2272-4663-277478268000", "Improv Wi-Fi", K_HOME),
  service("39b31fec-b63a-4ef7-b163-a7317872007f", "Inspector BLE", K_HOME),
  service(0xFE6A, "Kontakt.io", K_BEACON), service(0xFEB9, "LG webOS TV", K_MEDIA),
  service("632de001-604c-446b-a80f-7963e950f3fb", "Limitless Pendant", K_GLASSES),
  service(0xFE61, "Logitech", K_INPUT), service(0xFFF6, "Matter", K_HOME),
  service("6ba1b218-15a8-461f-9fa8-5dcae273eafd", "Meshtastic", K_RADIO),
  service("26d91a37-c279-4d0f-96a1-532ce41ce0f6", "myQ", K_HOME),
  service("06aa1910-f22a-11e3-9daa-0002a5d5c51b", "Nespresso", K_HOME),
  service("65241910-0253-11e7-93ae-92361f002671", "Nespresso", K_HOME),
  service("96600100-526e-4676-a11a-af1eb848165b", "Nespresso", K_HOME), service(0xFEB0, "Nest Weave", K_HOME),
  service("a92ee000-5501-11e4-916c-0800200c9a66", "Nuki", K_HOME),
  service("a92ee100-5501-11e4-916c-0800200c9a66", "Nuki", K_HOME),
  service("a92ee200-5501-11e4-916c-0800200c9a66", "Nuki", K_HOME),
  service("a92ee300-5501-11e4-916c-0800200c9a66", "Nuki", K_HOME),
  service("a92ae200-5501-11e4-916c-0800200c9a66", "Nuki", K_HOME),
  service("23ba7924-0000-1000-7450-346eac492e92", "Omi", K_GLASSES), service(0xFE04, "Openpath", K_HOME),
  service(0xFE32, "Orbit B-hyve", K_HOME),
  service("c5163c4b-9b63-570d-a3a8-407716f04276", "Owlet", K_FITNESS), service(0xFED9, "Pebble", K_WATCH),
  service("9eae1000-9d0d-48c5-aa55-33e27f9bc533", "Pinecil", K_OTHER),
  service("21c50462-67cb-63a3-5c4c-82b5b9939aeb", "Pokemon GO Plus", K_GAMING),
  service(0xFEEE, "Polar", K_FITNESS), service("60054001-f97c-c5a3-9941-1c799c307ddf", "Polara", K_OTHER),
  service("5ee1b93c-3df6-11e4-9d9f-164230d1df67", "Polara", K_OTHER), service(0xFDCD, "Qingping", K_HOME),
  service("e63215e5-7003-49d8-96b0-b024798fb901", "RadiaCode", K_HOME), service(0xFEB7, "Meta", K_UNKNOWN),
  service(0xFEB8, "Meta", K_UNKNOWN), service(0xFFFA, "Remote ID", K_DRONE),
  service("56d63956-93e7-11ee-b9d1-0242ac120002", "Retail LED sign", K_SIGN),
  service(0xFCE5, "Samsara", K_CAR), service(0xFCF4, "Schlage", K_HOME),
  service("ef090000-11d6-42ba-93b8-9dd7ec090aa9", "SensorPush", K_HOME),
  service("ef090000-11d6-42ba-93b8-9dd7ec090ab0", "SensorPush", K_HOME), service(0xFD81, "Sesame", K_HOME),
  service(0xFE45, "Snap Spectacles", K_GLASSES), service(0xFE51, "SRAM", K_FITNESS),
  service(0xFDFB, "Tandem", K_FITNESS), service(0xFE96, "Tesla", K_CAR), service(0xFE97, "Tesla", K_CAR),
  service(0x1860, "TPMS service", K_CAR), service(0xFE30, "Volkswagen", K_CAR),
  service(0xFE31, "Volkswagen", K_CAR), service(0xFE79, "Zebra", K_PRINTER),
  service("331a36f5-2459-45ea-9d95-6142f0c4b307", "Wallbox", K_CAR),     // EV chargers
  // ---- end of services ----

  // ---- names ----
  // Exact names first: a looser rule further down would get these wrong.
  name("epson*", K_PRINTER, "Epson"),                    // EPSON-WF-: not Sony's WF- earbuds
  name("*skycontroller*", K_DRONE, "Parrot"), name("*iplug*", K_CAR, "Dual iPlug"),
  name("*smarttag*", K_TRACKER, "Samsung"),              // Galaxy SmartTag
  name("*galaxy tab*", K_TABLET), name("*marauder*", K_HACKING, "Marauder / Deauther"),
  name("*miband*", K_WATCH, "Xiaomi"), name("*smartband*", K_WATCH),
  name("*find my*", K_TRACKER),
  // Card readers named by serial number, as Stripe lists them: BBPOS WisePad 3, Stripe M2.
  name("wpc#*", K_PAY), name("strm2*", K_PAY),
  // Insta360 GO 3S, then part of its serial number.
  name("go 3s *", K_CAMERA),
  // TVs and speakers first, so a JBL Flip or Bose SoundLink is a speaker, not headphones.
  // BOOM: Ultimate Ears; NAD App: NAD amplifiers; TCL S55: a soundbar.
  name("*tv~*", K_MEDIA), name("*soundbar*", K_MEDIA), name("*speaker*", K_MEDIA),
  name("*chromecast*", K_MEDIA), name("*roku*", K_MEDIA), name("*bravia*", K_MEDIA),
  name("*hisense*", K_MEDIA), name("*webos*", K_MEDIA), name("*ambilight*", K_MEDIA),
  name("*jbl flip*", K_MEDIA), name("*jbl charge*", K_MEDIA), name("*jbl go*", K_MEDIA),
  name("*jbl clip*", K_MEDIA), name("*jbl xtreme*", K_MEDIA), name("*boom*", K_MEDIA),
  name("*soundlink*", K_MEDIA), name("*echo *", K_MEDIA), name("*beolit*", K_MEDIA),
  name("*yamahaav*", K_MEDIA), name("*nad app*", K_MEDIA), name("*tcl s55*", K_MEDIA),
  // WH-, WF-: Sony; ATH-: Audio-Technica; MOMENTUM, ACCENTUM: Sennheiser; OpenRun: Shokz;
  // Liberty: Anker Soundcore.
  name("*buds*", K_EARBUDS), name("*airpods*", K_EARBUDS), name("*beats*", K_EARBUDS),
  name("oppo enco*", K_EARBUDS, "Oppo"),
  name("*wh-*", K_EARBUDS), name("*wf-*", K_EARBUDS), name("*headphone*", K_EARBUDS),
  name("*jabra*", K_EARBUDS), name("*ath-*", K_EARBUDS), name("*bose*", K_EARBUDS),
  name("*jbl*", K_EARBUDS), name("*momentum*", K_EARBUDS), name("*linkbuds*", K_EARBUDS),
  name("*shokz*", K_EARBUDS), name("*openrun*", K_EARBUDS), name("*skullcandy*", K_EARBUDS),
  name("*beoplay*", K_EARBUDS), name("*nothing ear*", K_EARBUDS), name("*liberty*", K_EARBUDS),
  name("*headset*", K_EARBUDS), name("*earbud*", K_EARBUDS), name("*tozo*", K_EARBUDS),
  name("*accentum*", K_EARBUDS),
  name("*watch~*", K_WATCH), name("*~band~*", K_WATCH), name("*fitbit*", K_WATCH), name("*~pebble~*", K_WATCH),
  name("*forerunner*", K_WATCH), name("*fenix*", K_WATCH),
  name("*iphone*", K_PHONE), name("*pixel*", K_PHONE), name("*galaxy*", K_PHONE), name("*phone*", K_PHONE),
  name("*ipad*", K_TABLET), name("*~tab~*", K_TABLET),
  name("*macbook*", K_COMPUTER), name("*imac*", K_COMPUTER), name("*laptop*", K_COMPUTER),
  name("*desktop*", K_COMPUTER), name("*thinkpad*", K_COMPUTER),
  name("*keyboard*", K_INPUT), name("*mouse*", K_INPUT), name("*mx *", K_INPUT),
  // MGI_Navigator: an electric golf buggy. ARIO_, HB_ (HelloRide): hire e-bikes, seen in Sydney.
  // BlackVue, 70mai: dash cams; OBD: car diagnostic plugs; FMC130, FMC920: Teltonika vehicle
  // trackers; CFMOTO: motorbikes and quad bikes. lime-: Lime share bikes and scooters; MIScooter:
  // Xiaomi; NBScooter: Segway-Ninebot. CCC3: a digital car key (see service FFF5).
  name("*mgi_navigator*", K_CAR), name("ario_*", K_CAR), name("hb_*", K_CAR), name("*byd*", K_CAR, "BYD"),
  name("*tws*", K_EARBUDS), name("st-speed*", K_FITNESS),            // TWS: true wireless earbuds
  name("blufi_*", K_HOME), name("iot ble", K_HOME),                  // BluFi: Espressif Wi-Fi setup
  name("azdome*", K_CAR, "AZDOME dashcam"), name("dashview*", K_CAR, "Dashcam"),
  name("ledble-*", K_HOME, "LED lights"), name("*le_audio", K_EARBUDS),
  name("*blackvue*", K_CAR), name("*70mai*", K_CAR), name("*obd*", K_CAR), name("*fmc130*", K_CAR),
  name("*fmc920*", K_CAR), name("cfmoto*", K_CAR), name("*tesla*", K_CAR), name("*~car~*", K_CAR),
  name("*lime-*", K_CAR), name("*scooter*", K_CAR), name("*e-bike*", K_CAR), name("*ebike*", K_CAR),
  // Piston Animal: a Dyson stick vacuum; bhyve: Orbit sprinkler timers; TP35: ThermoPro
  // thermometers; Ring: Amazon's doorbells; tcl_AC, MZZH: TCL and Midea air conditioners; Triones,
  // LED_BLE, ELK-BLE, MELK, LED-: LED lights; Furbo: a dog camera.
  name("*govee*", K_HOME, "Govee", SURE), name("*nanoleaf*", K_HOME), name("*haiku fan*", K_HOME),
  name("*robovac*", K_HOME), name("*piston animal*", K_HOME), name("*bhyve*", K_HOME),
  name("*tp35*", K_HOME), name("*vzug*", K_HOME), name("*pool_device*", K_HOME), name("ring *", K_HOME),
  name("*tcl_ac*", K_HOME), name("mzzh_*", K_HOME), name("*triones*", K_HOME), name("*led_ble*", K_HOME),
  name("elk-ble*", K_HOME), name("melk-*", K_HOME), name("led-*", K_HOME), name("furbo*", K_HOME),
  name("my fan", K_HOME), name("*bulb*", K_HOME), name("*light*", K_HOME), name("*plug*", K_HOME),
  name("*sensor*", K_HOME), name("*thermo*", K_HOME),
  name("*controller*", K_GAMING), name("*switch*", K_GAMING), name("*dualsense*", K_GAMING),
  name("*quest 3*", K_GAMING), name("*pokemon go*", K_GAMING),
  name("ccc3", K_CAR, "Digital car key"),
  name("tld2-*", K_CAR, "TopFlyTech"),                   // trackers that plug into a car's OBD port
  name("yccu_*", K_CAR, "Yamaha CCU"), name("qhm-*", K_HOME, "QHM LED lights"),
  name("xrs-###c*", K_RADIO, "GME"),                     // UHF CB radios
  name("*~vto####*", K_ACCESS, "Dahua intercom"),
  name("*air3deluxe*", K_EARBUDS, "SOUNDPEATS"), name("epic air*", K_EARBUDS, "JLab"),
  name("jlab*", K_EARBUDS, "JLab", SURE), name("earfun*", K_EARBUDS, "EarFun"), name("cleer *", K_EARBUDS, "Cleer"),
  name("soundpeats*", K_EARBUDS, "SOUNDPEATS"), name("earset", K_EARBUDS, "Bang & Olufsen"),
  name("b&o*", K_MEDIA, "Bang & Olufsen"),
  name("*soundbox*", K_MEDIA), name("earcase", K_EARBUDS),
  // FineVu: dash cams. GOFAR: a plug-in car monitor. Zoomo: e-bikes hired to delivery riders.
  name("finevu*", K_CAR, "FineVu"), name("*~gofar~*", K_CAR, "GOFAR"), name("zoomo*", K_CAR, "Zoomo"),
  name("spen *", K_INPUT, "Samsung S Pen"),
  name("pioneer_z*", K_CAR, "Pioneer"),                  // dash cams
  name("pocket link cth*", K_CAR, "Pocket Link"),        // coloured lights inside a car
  name("tank m# *", K_WATCH, "KOSPET"), name("tank t# *", K_WATCH, "KOSPET"),
  name("rv_alpha_*", K_CAR, "Autoxtreme"),               // dash cams
  name("rouge g4*", K_FITNESS, "Rouge"),                 // red light therapy panels
  name("rt12100*", K_HOME, "Pylontech"),                 // 12 V lithium batteries
  name("ble ef1220*", K_EARBUDS, "Creative"),            // Zen Hybrid Gen 2 headphones
  name("p t en *", K_BEACON, "ELA Innovation"),          // temperature sensors for transport
  name("sr mini", K_FITNESS, "iGPSPORT", SURE),          // a bike's radar and tail light
  name("node-bt-*", K_HOME, "Hunter"),                   // sprinkler controllers
  name("rw403b*", K_PRINTER, "MUNBYN"),                  // label printers
  name("admsw*", K_WATCH, "Bauhn"), name("axtro3*", K_WATCH, "AXTRO", SURE),
  name("easyconn_le*", K_CAR, "CarbitLink"),             // motorbike and car dashboards
  name("aerpro*", K_CAR, "Aerpro"),                      // car audio
  name("smu\?\?\?\?\?\?\?\?######", K_OTHER, "Huawei"),     // probably a Site Monitoring Unit: power gear at phone towers
  name("tymesh*", K_HOME, "Tuya"),                       // mesh lights
  // Probably the Ario hire bikes' helmet lock. SURE: the bytes where its maker ID goes read as Giatec's.
  name("ariotk*", K_CAR, "Ario", SURE),
  name("bass bp1*", K_EARBUDS, "Baseus"), name("timotwo*", K_OTHER, "LumenRadio"),   // TimoTwo: wireless stage lighting
  // From Fieldwatch, catalogue 170.
  name("wirelessone-*", K_CAR, "Air Lift"), name("+airtag", K_TRACKER, "Find My item"),
  name("fulife", K_HOME, "Alliance bt"), name("al hydra*", K_MEDIA, "Altec"),
  name("amazfit*", K_WATCH, "Amazfit"), name("solix *", K_HOME, "Anker SOLIX"),
  name("anker solix*", K_HOME, "Anker SOLIX"), name("apple pencil", K_INPUT, "Apple Pencil"),
  name("aranet4 *", K_HOME, "Aranet"), name("arlo_vmb_*", K_CAMERA, "Arlo"),
  name("aura s4t pro ble", K_EARBUDS, "Aura S4T Pro"), name("+autel", K_DRONE, "Autel"),
  name("pedal monster*", K_CAR, "Banks"), name("idash *", K_CAR, "Banks"),
  name("+bee pioneer", K_GLASSES, "Bee Pendant"), name("uv-pro", K_RADIO, "Benshi radio"),
  name("uv-50pro", K_RADIO, "Benshi radio"), name("ga-5wb", K_RADIO, "Benshi radio"),
  name("vr-n75", K_RADIO, "Benshi radio"), name("vr-n76", K_RADIO, "Benshi radio"),
  name("vr-n7500", K_RADIO, "Benshi radio"), name("vr-n7600", K_RADIO, "Benshi radio"),
  name("db50-b", K_RADIO, "Benshi radio"), name("ptt-z", K_RADIO, "BLE PTT button"),
  name("ptt-az", K_RADIO, "BLE PTT button"), name("ptt-z01", K_RADIO, "BLE PTT button"),
  name("biggerfive *", K_WATCH, "BIGGERFIVE"),         // kids' fitness bands
  name("bluedriv", K_CAR, "BlueDriver"), name("blueparrott*", K_EARBUDS, "BlueParrott"),
  name("botslab-g980hmc-\?\?\?\?", K_CAR, "Botslab"), name("rj-4230b_*", K_PRINTER, "Brother"),
  name("lmu_*", K_CAR, "CalAmp"), name("eosr50v_\?\?\?\?\?\?", K_CAMERA, "Canon"),
  name("eosm50", K_CAMERA, "Canon"), name("sx740", K_CAMERA, "Canon"), name("g7xm3_*", K_CAMERA, "Canon"),
  name("freecom*", K_EARBUDS, "Cardo"), name("cardo", K_EARBUDS, "Cardo"),
  name("catbtnt-*", K_CAR, "Caterpillar"), name("ceretone *", K_FITNESS, "Ceretone"),
  name("chb2020*", K_OTHER, "CHB"), name("cq60", K_HOME, "Chef iQ"), name("+chipolo", K_TRACKER, "Chipolo"),
  name("pm5 *", K_FITNESS, "Concept2"), name("coolledx", K_SIGN, "CoolLED"),
  name("coolledux", K_SIGN, "CoolLED"), name("coros *", K_WATCH, "COROS"),
  name("crazyflie*", K_DRONE, "Crazyflie"), name("fly12_*", K_CAMERA, "Cycliq"),
  name("cync-\?\?\?", K_HOME, "Cync"), name("+dexcom", K_FITNESS, "Dexcom"), name("dei-*", K_CAR, "Directed"),
  name("power2000*", K_HOME, "DJI Power"), name("+dormakaba", K_HOME, "dormakaba"),
  name("+saflok", K_HOME, "dormakaba"), name("+oracode", K_HOME, "dormakaba"), name("dreo*", K_HOME, "Dreo"),
  name("earfun wave pro", K_EARBUDS, "EarFun"), name("easystart_\?\?\?\?", K_HOME, "EasyStart"),
  name("+ecobee", K_HOME, "ecobee"), name("ef-r3*", K_HOME, "EcoFlow"),
  name("ekg-\?\?-\?\?-\?\?", K_FITNESS, "EKG"), name("et-* series", K_PRINTER, "Epson"),
  name("xp-* series", K_PRINTER, "Epson"), name("l3250 series", K_PRINTER, "Epson"),
  name("l6270 series", K_PRINTER, "Epson"), name("cc-rt-ble*", K_HOME, "eQ-3"),
  name("cc-rt-m-ble*", K_HOME, "eQ-3"), name("+estimote", K_BEACON, "Estimote"),
  name("+eufycam", K_CAMERA, "eufy Security"), name("t8502_*", K_HOME, "eufy Smart Lock"),
  name("eufy t91\?\?*", K_FITNESS, "eufy Smart Scale"), name("+even g1", K_GLASSES, "Even Realities G1 / G2"),
  name("even g2_*", K_GLASSES, "Even Realities G1 / G2"), name("fip-500-*", K_OTHER, "EXFO"),
  name("fellow aiden \?\?\?\?", K_HOME, "Fellow Aiden"), name("feniex 4200", K_CAR, "Feniex 4200"),
  name("fi-fc*", K_TRACKER, "Fi"), name("+fieldy", K_GLASSES, "Fieldy"), name("versa 2", K_WATCH, "Fitbit"),
  name("fixd", K_CAR, "FIXD"), name("+flipper", K_HACKING, "Flipper Zero"),
  name("+fossil", K_WATCH, "Fossil"),
  name("+friend pendant", K_GLASSES, "Friend Pendant"), name("dv3300-*", K_CAR, "Furrion"),
  name("gard pro*", K_CAMERA, "Gard Pro"), name("+garmin", K_WATCH, "Garmin"),
  name("ble_dezl*", K_WATCH, "Garmin"), name("homelink mirror", K_CAR, "Gentex"),
  name("gli1050*", K_SIGN, "GLI open sign"), name("gli1057*", K_SIGN, "GLI open sign"),
  name("gm_peps*", K_CAR, "GM phone-as-key"), name("gp-rvc-30-mppt", K_CAR, "Go Power"),
  name("+gopro", K_CAMERA, "GoPro"), name("+gotenna", K_RADIO, "goTenna"), name("gbk_*", K_HOME, "Govee"),
  name("ihoment_*", K_HOME, "Govee"), name("gv5108*", K_HOME, "Govee"), name("gv5111*", K_HOME, "Govee"),
  name("gvh5*", K_HOME, "Govee"), name("gvh6*", K_HOME, "Govee"), name("gvh7126*", K_HOME, "Govee"),
  name("gr-ac_*", K_HOME, "Gree"), name("alpha hwr*", K_HOME, "Grundfos"),
  name("grundfos", K_HOME, "Grundfos"), name("gt201*", K_OTHER, "GT201"),
  name("guardian\?*", K_BEACON, "Guardian"), name("+mammoth fan", K_HOME, "Haiku Fan"),
  name("pineapple_*", K_HACKING, "Hak5 Pineapple"), name("+wifi pineapple", K_HACKING, "Hak5 Pineapple"),
  name("hak5*", K_HACKING, "Hak5 Pineapple"), name("harpbt*", K_OTHER, "HarpBT"),
  name("+hatch rest", K_HOME, "Hatch"), name("hatch mini*", K_HOME, "Hatch"),
  name("havit space s1", K_EARBUDS, "HAVIT"), name("+helium", K_RADIO, "Helium"),
  name("hlk-ld2410*", K_HOME, "Hi-Link LD2410 radar"), name("+hmsoft", K_OTHER, "Hobby BLE serial"),
  name("hm-10*", K_OTHER, "Hobby BLE serial"), name("+cc41-a", K_OTHER, "Hobby BLE serial"),
  name("cc41*", K_OTHER, "Hobby BLE serial"), name("at-09*", K_OTHER, "Hobby BLE serial"),
  name("+jdy-08", K_OTHER, "Hobby BLE serial"), name("+jdy-10", K_OTHER, "Hobby BLE serial"),
  name("+jdy-16", K_OTHER, "Hobby BLE serial"), name("+jdy-31", K_OTHER, "Hobby BLE serial"),
  name("jdy-*", K_OTHER, "Hobby BLE serial"), name("+mlt-bt05", K_OTHER, "Hobby BLE serial"),
  name("+esp32", K_OTHER, "Hobby BLE serial"), name("holystone*", K_DRONE, "Holy Stone"),
  name("holy stone*", K_DRONE, "Holy Stone"), name("+honda", K_CAR, "Honda"), name("+acura", K_CAR, "Honda"),
  name("+honeywell home", K_HOME, "Honeywell Home"), name("lyric t*", K_HOME, "Honeywell Home"),
  name("xenon_*hc*", K_FITNESS, "Honeywell Xenon HC"),
  name("xenon_ccb-u00-h*", K_FITNESS, "Honeywell Xenon HC"),
  name("+ccb-u00-hc", K_FITNESS, "Honeywell Xenon HC"), name("1962h*", K_FITNESS, "Honeywell Xenon HC"),
  name("1952h*", K_FITNESS, "Honeywell Xenon HC"), name("1902h*", K_FITNESS, "Honeywell Xenon HC"),
  name("+hoverair", K_DRONE, "HOVERAir"), name("hp tuners mpvi3", K_CAR, "HP Tuners"),
  name("hubsan*", K_DRONE, "Hubsan"), name("+hyundai", K_CAR, "Hyundai"),
  name("icom bt(ic-705)", K_RADIO, "Icom IC-705"), name("icom bt(id-52)", K_RADIO, "Icom ID-52"),
  name("icom bt(id-5200)", K_RADIO, "Icom ID-5200"), name("icom bt-003", K_RADIO, "Icom UT-137"),
  name("icom bt-002", K_RADIO, "Icom VS-3"), name("+igloohome", K_HOME, "igloohome"),
  name("mob55-*", K_PAY, "Ingenico"), name("inspectorble-\?\?\?\?", K_HOME, "Inspector BLE"),
  name("+insta360", K_CAMERA, "Insta360"), name("ace pro*", K_CAMERA, "Insta360"),
  name("go 3*", K_CAMERA, "Insta360"), name("go ultra*", K_CAMERA, "Insta360"),
  name("one x*", K_CAMERA, "Insta360"), name("one rs*", K_CAMERA, "Insta360"),
  name("one r *", K_CAMERA, "Insta360"), name("total pa *", K_MEDIA, "ION Audio"),
  name("power glow 300_ble", K_MEDIA, "ION Audio"), name("iosix eld*", K_CAR, "IOSiX"),
  name("isotunes *", K_EARBUDS, "ISOtunes"), name("itag", K_TRACKER, "iTAG"),
  name("+jaguar", K_CAR, "Jaguar Land Rover"), name("+land rover", K_CAR, "Jaguar Land Rover"),
  name("+range rover", K_CAR, "Jaguar Land Rover"), name("+harman", K_EARBUDS, "JBL / Harman"),
  name("hk onyx studio 4", K_EARBUDS, "JBL / Harman"), name("onyx studio 9", K_EARBUDS, "JBL / Harman"),
  name("+jlab", K_EARBUDS, "JLab"), name("clearsky smart fleet", K_CAR, "JLG ClearSky"),
  name("jci-se-*", K_HOME, "Johnson Controls"), name("m3is*", K_FITNESS, "Keiser"),
  name("drv-a*", K_CAR, "Kenwood dashcam"), name("khs-55bt", K_RADIO, "Kenwood KHS-55BT"),
  name("khs-56bt*", K_RADIO, "Kenwood KHS-56BT"), name("+unikey", K_HOME, "Kevo"),
  name("kodak instant-*", K_PRINTER, "Kodak"), name("+kontakt", K_BEACON, "Kontakt.io"),
  name("+kwikset", K_HOME, "Kwikset"), name("lednetwf*", K_HOME, "LEDnetWF"), name("lap-*", K_HOME, "Levoit"),
  name("core300*", K_HOME, "Levoit"), name("core200*", K_HOME, "Levoit"), name("core400*", K_HOME, "Levoit"),
  name("luh-*", K_HOME, "Levoit"), name("lg s77s*", K_MEDIA, "LG speaker"),
  name("lg s70tr*", K_MEDIA, "LG speaker"), name("lg sh4*", K_MEDIA, "LG speaker"),
  name("lg spm2*", K_MEDIA, "LG speaker"), name("lg ck43*", K_MEDIA, "LG speaker"),
  name("lg ck99*", K_MEDIA, "LG speaker"), name("lg ckm4*", K_MEDIA, "LG speaker"),
  name("lg cl98*", K_MEDIA, "LG speaker"), name("lg s20a*", K_MEDIA, "LG speaker"),
  name("lhb-*", K_GAMING, "Lighthouse"), name("+limitless", K_GLASSES, "Limitless Pendant"),
  // Wi-Fi and 4G boxes with Quectel radios, named by room: "upstairs.A5.WIFI", "Bar.A5.4G".
  name("*.a5.wifi", K_NETWORK), name("*.a5.4g", K_NETWORK), name("gateway ble", K_NETWORK),
  name("linksys*", K_NETWORK, "Linksys"), name("lciremote*", K_CAR, "Lippert"),
  name("+lockly", K_HOME, "Lockly"), name("+logitech", K_INPUT, "Logitech"),
  name("m720 triathlon", K_INPUT, "Logitech"), name("+deauther", K_HACKING, "Marauder / Deauther"),
  name("mqfob", K_CAR, "Marquardt"), name("stanmore ii", K_MEDIA, "Marshall"),
  name("stanmore iii [le]", K_MEDIA, "Marshall"), name("acton iii [le]", K_MEDIA, "Marshall"),
  name("acton ii", K_MEDIA, "Marshall"), name("+dynamo 1100x", K_MEDIA, "MartinLogan"),
  name("+master lock", K_HOME, "Master Lock"), name("mentra_live*", K_GLASSES, "Mentra Live glasses"),
  name("xyble_*", K_GLASSES, "Mentra Live glasses"), name("+mercedes", K_CAR, "Mercedes MBUX"),
  name("+meshcore", K_RADIO, "MeshCore"), name("+meshtastic", K_RADIO, "Meshtastic"),
  name("quest", K_GAMING, "Meta Quest"), name("quest *", K_GAMING, "Meta Quest"),
  name("quest-*", K_GAMING, "Meta Quest"), name("meta quest*", K_GAMING, "Meta Quest"),
  name("+minew", K_BEACON, "Minew"), name("mini-atmosphere", K_HOME, "Mini-Atmosphere"),
  name("miofive_s1_*", K_CAR, "Miofive"), name("mocreo", K_HOME, "MOCREO"),
  name("rr270 app", K_EARBUDS, "Monster"), name("sba36g app", K_EARBUDS, "Monster"),
  name("adbv32*", K_CAR, "Motive"), name("adbv52jg\?\?\?\?\?\?", K_CAR, "Motive"),
  name("movesense *", K_FITNESS, "Movesense"), name("myq-*", K_HOME, "myQ"),
  name("narwal-\?\?\?\?\?\?", K_HOME, "Narwal"), name("neewer*", K_HOME, "NEEWER"),
  name("+vertuo", K_HOME, "Nespresso"), name("venus_*", K_HOME, "Nespresso"),
  name("+nestcam", K_CAMERA, "Nest"), name("+nest cam", K_CAMERA, "Nest"),
  name("+nest-hello", K_CAMERA, "Nest"), name("nest-*", K_CAMERA, "Nest"), name("+nissan", K_CAR, "Nissan"),
  name("omi-*", K_GLASSES, "Omi"), name("+openglass", K_GLASSES, "Omi"), name("+omron", K_FITNESS, "Omron"),
  name("hem-*", K_FITNESS, "Omron"), name("blesmart_*", K_FITNESS, "Omron"),
  name("onn. tws open-ear pro", K_EARBUDS, "onn."), name("oontz*", K_EARBUDS, "OontZ"),
  name("oral-b toothbrush", K_HOME, "Oral-B"), name("b-hyve*", K_HOME, "Orbit B-hyve"),
  name("philips s####", K_HOME, "Philips"),              // Philips shavers
  name("osmoaction*", K_CAMERA, "Osmo"), name("osmo action*", K_CAMERA, "Osmo"),
  name("osmopocket*", K_CAMERA, "Osmo"), name("osmo pocket*", K_CAMERA, "Osmo"),
  name("osmo360*", K_CAMERA, "Osmo"), name("osmo 360*", K_CAMERA, "Osmo"),
  name("osmonano*", K_CAMERA, "Osmo"), name("osmo nano*", K_CAMERA, "Osmo"),
  name("xtraedgepro*", K_CAMERA, "Osmo"), name("xtra edge pro*", K_CAMERA, "Osmo"),
  name("osmo_*", K_CAMERA, "Osmo"), name("tm5040 *", K_HOME, "Otodata"),
  name("pt30_\?\?\?\?", K_CAR, "Pacific Track"), name("+anafi", K_DRONE, "Parrot"),
  name("+bebop", K_DRONE, "Parrot"), name("+paxton", K_HOME, "Paxton"), name("net2*", K_HOME, "Paxton"),
  name("+pebblebee", K_TRACKER, "Pebblebee / moto tag"), name("+moto tag", K_TRACKER, "Pebblebee / moto tag"),
  name("hue color lamp*", K_HOME, "Philips Hue"), name("hue white*", K_HOME, "Philips Hue"),
  name("r-phonak hearing aid", K_FITNESS, "Phonak"), name("l-phonak hearing aid", K_FITNESS, "Phonak"),
  name("pinecil-*", K_OTHER, "Pinecil"), name("pbl3-*", K_HOME, "Pit Boss"),
  name("pbm-*", K_HOME, "Pit Boss"), name("pbm2-*", K_HOME, "Pit Boss"), name("pbt-*", K_HOME, "Pit Boss"),
  name("pbg-*", K_HOME, "Pit Boss"), name("platco*", K_MEDIA, "Platco"),
  name("+plaud note", K_GLASSES, "Plaud Note"), name("pkt01_*", K_GLASSES, "Pocket"),
  name("polar*", K_FITNESS, "Polar"), name("porkchop", K_HACKING, "Porkchop"),
  name("m5porkchop*", K_HACKING, "Porkchop"), name("+porsche", K_CAR, "Porsche"),
  name("potensic*", K_DRONE, "Potensic"), name("powerdriver-*", K_HOME, "PowerDrive"),
  name("powerdrive plus", K_HOME, "PowerDrive"), name("powerstep-\?\?\?\?\?\?", K_CAR, "PowerStep"),
  name("prepwizard*", K_HOME, "PrepWizard"), name("arrowq*", K_CAR, "Procon"), name("pura-*", K_HOME, "Pura"),
  name("pcar-*", K_HOME, "Pura"), name("+pwnagotchi", K_HACKING, "Pwnagotchi"),
  name("atticfan_*", K_HOME, "QuietCool"), name("+radiacode", K_HOME, "RadiaCode"),
  name("+wisgate", K_RADIO, "RAK WisGate"), name("+ray-ban", K_UNKNOWN, "Meta"),
  name("+rayban", K_UNKNOWN, "Meta"), name("+meta view", K_UNKNOWN, "Meta"),
  name("+oakley meta", K_UNKNOWN, "Meta"), name("meta rb display*", K_UNKNOWN, "Meta"),
  name("razer *", K_EARBUDS, "Razer"), name("+reolink", K_CAMERA, "Reolink"),
  name("resmed *", K_FITNESS, "ResMed"), name("ring-*", K_HOME, "Ring"), name("rinnai *", K_HOME, "Rinnai"),
  name("ringconn *", K_FITNESS, "RingConn"),          // smart rings, as Oura's
  name("+rivian", K_CAR, "Rivian"), name("rnode \?\?\?\?", K_RADIO, "RNode"),
  name("pmx-1", K_MEDIA, "Rockford Fosgate"), name("rove_*", K_CAR, "Rove"), name("rt270", K_CAR, "RT270"),
  name("+ruuvi", K_HOME, "Ruuvi"), name("+salto", K_HOME, "SALTO"), name("+samsara", K_CAR, "Samsara"),
  name("[oven]*", K_HOME, "Samsung appliance"), name("samsung range*", K_HOME, "Samsung appliance"),
  name("bespoke refrig*", K_HOME, "Samsung appliance"), name("bespoke family*", K_HOME, "Samsung appliance"),
  name("+smart tag", K_TRACKER, "Samsung SmartTags"), name("[monitor] samsung*", K_MEDIA, "Samsung TV"),
  name("+smart monitor", K_MEDIA, "Samsung TV"), name("+schlage", K_HOME, "Schlage"),
  name("+sennheiser", K_EARBUDS, "Sennheiser"), name("myco2", K_HOME, "Sensirion"),
  name("sht4\? gadget", K_HOME, "Sensirion"),
  name("shelly1pmminig4-\?\?\?\?\?\?\?\?\?\?\?\?", K_HOME, "Shelly 1PM Mini Gen4"),
  name("sbdw-002c", K_HOME, "Shelly BLU"), name("sbbt-002c", K_HOME, "Shelly BLU"),
  name("sbht-003c", K_HOME, "Shelly BLU"), name("sbmo-003z", K_HOME, "Shelly BLU"),
  name("+openfit", K_EARBUDS, "Shokz"), name("skdy *", K_EARBUDS, "Skullcandy"),
  name("crusher evo", K_EARBUDS, "Skullcandy"), name("dime 360-ble", K_EARBUDS, "Skullcandy"),
  name("+skydio", K_DRONE, "Skydio"), name("smart bed *", K_HOME, "Sleep Number"),
  name("sleeptracker*", K_FITNESS, "SleepTracker"), name("smartbox-\?\?\?\?", K_CAR, "SmartBox"),
  name("+snap spectacles", K_GLASSES, "Snap Spectacles"), name("+spectacles", K_GLASSES, "Snap Spectacles"),
  name("sonnet 3", K_FITNESS, "SONNET 3"), name("+sonos", K_MEDIA, "Sonos"),
  name("soundcore*", K_EARBUDS, "soundcore"), name("soundpeats air5 pro+", K_EARBUDS, "SOUNDPEATS"),
  name("st-nimbus*", K_MEDIA, "Soundstream"), name("sp110e", K_HOME, "SP110E"),
  name("sp548e", K_HOME, "SP548E"), name("speedcheck-\?\?\?\?\?\?", K_SIGN, "SpeedCheck"),
  name("square reader \?\?\?\?", K_PAY, "Square"), name("sram \?\?\?\?\?\?\?\?\?\?", K_FITNESS, "SRAM"),
  name("tsp100*", K_PRINTER, "Star Micronics"), name("+subaru", K_CAR, "Subaru"),
  name("swellpro*", K_DRONE, "SwellPro"), name("+tapo", K_CAMERA, "Tapo"),
  name("taramps pro", K_MEDIA, "TARAMPS"), name("+tedee", K_HOME, "Tedee"), name("tello*", K_DRONE, "Tello"),
  name("+cybertruck", K_CAR, "Tesla"), name("+tstpms", K_CAR, "Tesla tsTPMS"),
  name("td-h9*", K_RADIO, "TIDRADIO TD-H9"), name("+tirecheck", K_CAR, "TireCheck"),
  name("+toyota", K_CAR, "Toyota"), name("+lexus", K_CAR, "Toyota"),
  name("trane_ble_device", K_HOME, "Trane"), name("carback", K_CAR, "Trek CarBack"),
  name("tribit stormbox blast", K_MEDIA, "Tribit"), name("trimble *", K_OTHER, "Trimble"),
  name("no connect tb *", K_EARBUDS, "Turtle Beach"), name("type_s_led_*", K_CAR, "Type S LED"),
  name("uber beacon", K_BEACON, "Uber Beacon"), name("+unifi", K_NETWORK, "UniFi"),
  name("+ubiquiti", K_NETWORK, "UniFi"), name("uap-*", K_NETWORK, "UniFi"),
  name("ap-ubwapm-*", K_NETWORK, "UniFi"), name("airfiber 60 lr *", K_NETWORK, "UniFi"),
  name("veepeak", K_CAR, "Veepeak"), name("ios-vlink", K_CAR, "Vgate iCar"),
  name("bhm-88", K_RADIO, "VGC BHM-88"), name("smartsolar *", K_HOME, "Victron"),
  name("smartshunt *", K_HOME, "Victron"), name("cerbo gx *", K_HOME, "Victron"),
  name("vivint-hub-*", K_CAMERA, "Vivint"), name("dbc350_*", K_CAMERA, "Vivint"),
  name("halibut2-*", K_CAMERA, "Vivint"), name("vm-207-ble", K_MEDIA, "VM-207"),
  name("+volkswagen", K_CAR, "Volkswagen"), name("+vuzix", K_GLASSES, "Vuzix"),
  name("walkie-talkie", K_RADIO, "Walkie-talkie"), name("whoop*", K_FITNESS, "WHOOP"),
  name("wbb5cp*", K_FITNESS, "WHOOP"), name("com-dex *", K_FITNESS, "Widex"),
  name("+withings", K_FITNESS, "Withings"), name("wbs0*", K_FITNESS, "Withings"),
  name("elemnt *", K_FITNESS, "Wahoo"),                // ELEMNT bike computers
  name("+bpm connect", K_FITNESS, "Withings"), name("wq-87x*", K_CAR, "WQ scooter"),
  name("wq-88x*", K_CAR, "WQ scooter"), name("+wyzecam", K_CAMERA, "Wyze"),
  name("ssm-bt10", K_RADIO, "Yaesu SSM-BT10"), name("ssm-bt20", K_RADIO, "Yaesu SSM-BT20"),
  name("ysccu_*", K_CAR, "Yamaha CCU"), name("yuneec*", K_DRONE, "Yuneec"),
  // ---- end of names ----

  // ---- makers ----
  maker(0x004C, "Apple", K_UNKNOWN),
  maker(0x0006, "Microsoft", K_UNKNOWN),
  maker(0x0075, "Samsung", K_UNKNOWN),
  maker(0x00E0, "Google", K_UNKNOWN),
  maker(0x0087, "Garmin", K_WATCH),
  maker(0x006B, "Polar", K_FITNESS),
  maker(0x009E, "Bose", K_EARBUDS),
  maker(0x012D, "Sony", K_UNKNOWN),
  maker(0x0057, "Harman", K_EARBUDS),
  maker(0x01DA, "Logitech", K_INPUT),
  maker(0x00C4, "LG", K_MEDIA),
  maker(0x027D, "Huawei", K_UNKNOWN),
  maker(0x0171, "Amazon", K_UNKNOWN),
  maker(0x038F, "Xiaomi", K_UNKNOWN),
  maker(0x0499, "Ruuvi", K_HOME),
  maker(0x0969, "SwitchBot", K_HOME),
  maker(0xEC88, "Govee", K_HOME),
  maker(0x0059, "Nordic", K_UNKNOWN),
  maker(0x02E5, "Espressif", K_UNKNOWN),
  maker(0x000F, "Broadcom", K_UNKNOWN),
  maker(0x000A, "Qualcomm", K_UNKNOWN),
  maker(0x05A7, "Sonos", K_MEDIA),
  maker(0x08AA, "DJI", K_DRONE),
  maker(0x067C, "Tile", K_TRACKER),
  maker("Sennheiser", K_EARBUDS),
  maker("Chipolo", K_TRACKER),
  maker("BYD", K_CAR),
  maker(0x03C3, "Casambi", K_HOME),
  maker(0x0819, "Hunter Douglas", K_HOME),
  maker(0x0A12, "Dyson", K_HOME),
  maker(0x06A8, "Midea", K_HOME),
  maker(0x06D0, "Etekcity", K_HOME),
  maker(0x02E1, "Victron Energy", K_HOME),          // solar and batteries
  maker(0x06C1, "Alarm.com", K_HOME),               // alarms
  maker(0x1142, "Eight Sleep", K_HOME),             // mattresses
  maker(0x07C9, "Skullcandy", K_EARBUDS),
  maker(0x020E, "Omron", K_FITNESS),                // health monitors
  maker("Verkada", K_HOME),                         // cameras and door locks
  maker("JM Zengge", K_HOME),                       // light controllers
  maker("FUJIFILM", K_CAMERA), maker("SIGMA", K_CAMERA),
  maker("Audio-Technica", K_EARBUDS), maker("Nura", K_EARBUDS), maker("Razer", K_EARBUDS),
  maker("vivo Mobile", K_ANDROID), maker("Honor Device", K_ANDROID), maker("TRANSSION", K_ANDROID),
  maker("8Bitdo", K_GAMING), maker("Holy Stone", K_DRONE), maker("Raspberry Pi", K_COMPUTER),
  maker("TP-Link", K_NETWORK), maker("Elatec", K_ACCESS),             // Elatec: card readers
  maker("Ypsomed", K_FITNESS),                      // insulin pens and pumps
  maker("Niko", K_HOME), maker("AwoX", K_HOME),     // switches; smart lights
  maker("Guangzhou Shiyuan", K_MEDIA),              // CVTE: TVs and displays
  maker("Zhong Shan City Richsound", K_MEDIA), maker("Edifier", K_MEDIA),   // speakers
  maker("FedEx", K_TRACKER),                        // parcel trackers
  maker("Sunitec", K_EARBUDS), maker("Tiinlab", K_EARBUDS),          // headsets; earphones (FCC 2ASDI)
  maker("Guangxi Hesheng", K_EARBUDS), maker("Dongguan Liesheng", K_EARBUDS),   // QCY; Haylou
  maker("Shenzhen Boomtech", K_EARBUDS),            // Bluetooth headphone and TWS designs
  maker("Dongguan Huayin", K_EARBUDS),              // dual-mode audio, its address in the data
  maker("Suzhou Pairlink", K_HOME),                 // Bluetooth mesh lighting
  maker("Mahr", K_OTHER),                           // measuring gauges
  maker(0x026C, "Efento", K_HOME), maker("Efento", K_HOME),   // temperature and humidity loggers
  service(0xFEB1, "Electronics Tomorrow", K_HOME),  // weather stations, temperature loggers
  maker("u-blox", K_OTHER),                         // industrial Bluetooth modules and serial adapters
  maker("Cambridge Silicon Radio", K_EARBUDS),      // CSR audio chips: headphones and speakers
  maker(0x0E25, "Hikvision", K_CAMERA), maker("Hikvision", K_CAMERA),   // security cameras
  maker("Nanjing Magewell", K_OTHER),               // video capture and streaming boxes
  name("ev07b*", K_TRACKER, "Eview"),               // Eview EV-07B GPS SOS pendant
  name("fm?00?_*", K_CAR, "Teltonika"),           // FMB001/FMC001/FMM001 OBD vehicle trackers
  maker(0x05D6, "Jieli", K_EARBUDS),                // Jieli audio chips: earbuds and speakers
  name("bass b*", K_EARBUDS, "Baseus"),             // Baseus Bass BP1, BS1, BC1, BF1 earbuds
  name("bowie *", K_EARBUDS, "Baseus"),             // Baseus Bowie H1 Pro headphones
  name("plaud_note*", K_GLASSES, "Plaud Note"),     // the same, as PLAUD_NOTE
  name("hk10 ultra*", K_WATCH, "HK10 Ultra"),
  name("ryze elevate*", K_WATCH, "Ryze"), name("ryze trek*", K_WATCH, "Ryze"),   // smartwatches
  name("active+ mini", K_WATCH, "Kogan"),           // Kogan Active+ Mini smartwatch
  name("active+ ii", K_WATCH, "Kogan"),             // Kogan Active+ II smartwatch
  name("keepb5-*", K_WATCH, "Keep"),                // Keep B5 fitness band
  name("power1000v2-*", K_HOME, "DJI Power"),       // DJI Power 1000 V2 power station
  name("anko#*", K_UNKNOWN, "Anko"),                // Kmart's brand: watches, scales, speakers
  name("tsth1-b", K_HOME, "TopFlyTech"),            // temperature and humidity sensor
  name("sierzega *", K_SIGN, "Sierzega"),           // radar speed display signs
  name("myzone-*", K_FITNESS, "Myzone"),            // heart rate belts
  name("acaia*", K_HOME, "Acaia"),                  // coffee scales
  name("+nutale", K_TRACKER, "Nutale"),             // item trackers
  name("smart ring", K_FITNESS),                    // unbranded smart rings
  name("ap_locate #####", K_BEACON),                // location beacons, seen at MONA, Hobart
  name("m02s_*", K_PRINTER, "Phomemo"),             // Phomemo M02S label printer
  name("motif *", K_EARBUDS, "Marshall"),           // Marshall Motif earbuds
  name("edifier*", K_MEDIA, "Edifier"),
  name("daikin", K_HOME, "Daikin"),                 // air conditioners
  name("whill*", K_CAR, "WHILL"),                   // electric wheelchairs
  name("secretlab *", K_HOME, "Secretlab"),         // MAGRGB desk lighting
  name("x2d 100c*", K_CAMERA, "Hasselblad"),
  name("ddp??????", K_MEDIA),                       // TVs: CVTE and AltoBeam TV boards, the name ends in the address
  maker(0x0602, "Geberit", K_HOME), service(0xFD48, "Geberit", K_HOME),   // shower toilets
  maker(0x009F, "Suunto", K_WATCH), maker(0x01FC, "Wahoo Fitness", K_FITNESS),
  maker(0x0C81, "Carrier", K_HOME),                 // air conditioning
  maker(0x00DC, "Procter & Gamble", K_HOME), service(0xFE0D, "Procter & Gamble", K_HOME),   // Oral-B, Braun
  maker(0x02B6, "Schneider Electric", K_HOME),
  service(0xFD77, "Withings", K_FITNESS),
  service(0xFEFF, "GN Netcom", K_EARBUDS),          // Jabra
  data(0x0526, "beac", "Honeywell", K_BEACON),      // AltBeacon
  maker(0x0488, "Automotive Data Solutions", K_CAR),   // remote car starters
  maker(0x034C, "HM Electronics", K_EARBUDS),       // drive-through headsets
  maker(0x0876, "SmartResQ", K_FITNESS),            // CPR training
  maker(0x1050, "Hangzhou Sneuro Medical", K_FITNESS),
  maker(0x02D9, "Fliegl", K_CAR),                   // farm trailers
  maker(0x022B, "Tesla", K_CAR),
  maker(0x02AB, "BBPOS", K_PAY),                    // card readers: Stripe's
  maker(0x0AEB, "Square", K_PAY),
  maker("Shanghai Sunmi", K_PAY),                   // tills
  maker(0x0055, "Plantronics", K_EARBUDS),
  maker(0x0BA3, "Sonova Consumer Hearing", K_EARBUDS),// Sennheiser's headphones
  maker("Tozo", K_EARBUDS),
  maker(0x0CAC, "Shenzhen Shokz", K_EARBUDS),
  maker(0x065A, "Marshall Group", K_MEDIA),
  maker(0x0B9E, "Audio Partnership", K_MEDIA),      // Cambridge Audio
  maker("GE Appliances", K_HOME),
  maker(0x0B27, "Lumi United Technology", K_HOME),  // Aqara
  maker("Hangzhou Ezviz", K_HOME),                  // cameras
  maker(0x03C1, "Ember Technologies", K_HOME),      // heated mugs
  maker(0x0553, "Nintendo", K_GAMING),
  maker(0x02B2, "Oura Health", K_FITNESS),
  maker(0x0258, "Devialet", K_MEDIA),               // Phantom speakers, soundbars
  maker(0x04D0, "Olympus", K_CAMERA),               // OM-D and PEN cameras (OI.Share)
  maker(0x02A0, "Polaroid", K_CAMERA),              // listed as Impossible Camera: Flip, Now+, I-2
  maker(0x0450, "Teenage Engineering", K_MEDIA),    // CH-8 singing dolls, OB-4 speaker
  maker(0x01F9, "Medtronic", K_FITNESS),            // glucose sensors, as Dexcom's
  maker(0x035E, "Naya Health", K_FITNESS),          // breast pumps
  maker(0x00A4, "LINAK", K_HOME),                   // standing desk controls
  maker(0x05B2, "Carel", K_OTHER),                  // refrigeration and air-conditioning controllers
  maker(0x0933, "SRAM", K_FITNESS),                 // bike parts
  maker(0x0157, "Anhui Huami", K_WATCH),            // Amazfit
  maker(0x0DA4, "HP Tuners", K_CAR),                // car tuning: before HP, as names match on their first words
  maker(0x011B, "Hewlett Packard Enterprise", K_UNKNOWN),// servers: before Hewlett Packard, the same
  maker(0x0065, "HP", K_PRINTER),
  maker("Hewlett Packard", K_PRINTER),
  maker(0x0040, "Seiko Epson", K_PRINTER),
  maker("Escea", K_HOME),                           // gas fireplaces
  maker("Respironics", K_FITNESS),                  // sleep apnoea machines
  maker(0x03FB, "Nox Medical", K_FITNESS),          // sleep monitors
  maker("Signify", K_HOME),                         // Philips Hue
  maker("Tuya", K_HOME),
  maker(0x03BB, "Abbott", K_FITNESS),                    // glucose sensors
  maker(0x0B19, "WBS Technology", K_OTHER),              // emergency and exit lights
  maker(0x0578, "Wellington Drive", K_OTHER),            // shops' drinks fridges
  maker("Ubiquiti", K_NETWORK), maker("Inner Range", K_ACCESS),
  maker("Cisco Meraki", K_NETWORK), maker("Nokia Solutions and Network", K_NETWORK),
  maker("Zebra Technologies", K_PRINTER), maker("Bang & Olufsen", K_MEDIA),
  maker(0x020F, "Comodule", K_CAR),                      // the electronics in hire e-bikes and scooters
  maker("Texa", K_CAR), maker("Visteon", K_CAR),         // car diagnostics; dashboards
  maker(0x034D, "Axon", K_OTHER),                        // tasers and police body cameras
  maker(0x0D23, "Gree", K_HOME),                         // air conditioners
  maker("Legrand", K_HOME), maker("Clipsal", K_HOME),    // light switches and power points
  maker("SteelSeries", K_GAMING),
  // From Fieldwatch, catalogue 170.
  maker(0x0346, "Acuity lighting", K_HOME), maker(0x0A30, "Air-Weigh", K_CAR),
  maker(0x0334, "Airthings", K_HOME), maker(0x0702, "Aranet", K_HOME),
  maker(0x012E, "HID or Yale access", K_ACCESS), maker(0x0124, "HID or Yale access", K_ACCESS),
  maker(0x0BDE, "HID or Yale access", K_ACCESS), maker(0x010E, "Audi MMI", K_CAR),
  maker(0x01D1, "August", K_HOME), maker(0x0133, "Blue Maestro", K_HOME), maker(0x05EB, "BMW", K_CAR),
  maker(0x0C34, "BYD", K_CAR), maker(0x05CD, "Chef iQ", K_HOME), maker(0x00D0, "Dexcom", K_FITNESS),
  maker(0x0C64, "dormakaba", K_HOME), maker(0x07D6, "ecobee", K_HOME), maker(0x0BB0, "Ecolab", K_HOME),
  maker(0x0757, "ELA Innovation", K_BEACON), maker(0x015D, "Estimote", K_BEACON),
  maker(0x10F9, "Even Realities G1 / G2", K_GLASSES), maker(0x018E, "Fitbit", K_WATCH),
  maker(0x0127, "FOBO TPMS", K_CAR), maker(0x0068, "GM hotspot", K_CAR),
  maker(0x0089, "GN Hearing", K_FITNESS), maker(0x0B99, "Goodyear TPMS", K_CAR),
  maker(0x02F2, "GoPro", K_CAMERA), maker(0x0434, "Hatch", K_HOME), maker(0x070A, "Huf", K_CAR),
  maker(0x0426, "Husqvarna", K_HOME), maker(0x01A5, "iFIT", K_FITNESS), maker(0x05BA, "igloohome", K_HOME),
  maker(0x10D7, "Insta360", K_CAMERA), maker(0x0AB1, "InVue", K_HOME), maker(0x0600, "iRobot", K_HOME),
  maker(0x020B, "Jaguar Land Rover", K_CAR), maker(0x0753, "JLG ClearSky", K_CAR),
  maker(0x0102, "Keiser", K_FITNESS), maker(0x015E, "Kevo", K_HOME), maker(0x01FD, "Kontakt.io", K_BEACON),
  maker(0x014B, "Master Lock", K_HOME), maker(0x017C, "Mercedes MBUX", K_CAR), maker(0x0878, "myQ", K_HOME),
  maker(0x080B, "Nanoleaf", K_HOME), maker(0x0225, "Nespresso", K_HOME),
  maker(0x01B5, "Nest Thermostat", K_HOME), maker(0x0BA6, "Nissan", K_CAR),
  maker(0x0360, "Omnipod", K_FITNESS), maker(0x00C5, "Onset", K_HOME), maker(0x03B1, "Otodata", K_HOME),
  maker(0x0E32, "Pacific TPMS", K_CAR), maker(0x0196, "Paxton", K_HOME), maker(0x0154, "Pebble", K_WATCH),
  maker(0x0EEA, "Pebble", K_WATCH), maker(0x087F, "Phillips Connect", K_CAR), maker(0x0120, "Porsche", K_CAR),
  maker(0x0BD3, "Procon", K_CAR), maker(0x0BD8, "Pura", K_HOME), maker(0x038D, "ResMed", K_FITNESS),
  maker(0x0941, "Rivian", K_CAR), maker(0x0199, "SALTO", K_HOME), maker(0x0B6B, "Samsara", K_CAR),
  maker(0x013B, "Schlage", K_HOME), maker(0x0601, "Schrader TPMS", K_CAR),
  maker(0x0494, "Sennheiser", K_EARBUDS), maker(0x06B1, "SimpliSafe", K_CAMERA),
  maker(0x07CD, "Smart Wave", K_HOME), maker(0x03C2, "Snap Spectacles", K_GLASSES),
  maker(0x01B0, "Star Micronics", K_PRINTER), maker(0x00BA, "Starkey", K_FITNESS),
  maker("Cochlear", K_FITNESS),                     // hearing implants
  maker(0x0399, "Nikon", K_CAMERA),
  maker(0x0BA9, "Allterco Robotics", K_HOME),       // Shelly
  maker("Cricut", K_OTHER),                         // craft cutting machines
  maker("Swirl Networks", K_BEACON),                // shop beacons; not by service FEEA, which KOSPET watches send too
  maker(0x01F4, "Supra", K_ACCESS),                 // UTC Fire and Security: Supra real estate key boxes
  maker(0x0266, "ThermaCELL", K_OTHER),             // Schawbel Technologies: heated insoles and hand warmers
  maker(0x0A10, "Subaru", K_CAR), maker(0x0725, "Tedee", K_HOME), maker(0x0BA2, "TireCheck", K_CAR),
  maker(0x0977, "Toyota", K_CAR), maker(0x086F, "Trackunit", K_CAR), maker(0x00D9, "Turtle Beach", K_EARBUDS),
  maker(0x07D0, "Tuya", K_HOME), maker(0x0DE8, "Vivint", K_CAMERA), maker(0x0058, "Vizio", K_MEDIA),
  maker(0x011F, "Volkswagen", K_CAR), maker(0x060C, "Vuzix", K_GLASSES), maker(0x01E0, "Widex", K_FITNESS),
  maker(0x0870, "Wyze", K_CAMERA),
  // ---- end of makers ----
};

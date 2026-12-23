// Runs the app's sorting (firmware/src/sorting.h) over a log of unknown devices from the SD
// card, to see what new rules would sort. Prints the count by kind and maker, then the names
// still Unknown. With oui.bin (tools/make_names.py), public addresses are looked up in the
// address register too, as the app does.
//   c++ -O2 -std=c++17 -I firmware/src tools/replay.cpp -o build/replay
//   build/replay unknown.jsonl [build/oui.bin]
#include <stdio.h>
#include <map>
#include <string>
#include <vector>
#include "sorting.h"

static std::string field(const std::string &line, const char *key) {   // a string field
  std::string k = std::string("\"") + key + "\":\"";
  size_t i = line.find(k);
  if (i == std::string::npos) return "";
  i += k.size();
  return line.substr(i, line.find('"', i) - i);
}

static std::vector<uint8_t> unhex(const std::string &h) {
  std::vector<uint8_t> b;
  for (size_t i = 0; i + 1 < h.size(); i += 2) b.push_back(std::stoi(h.substr(i, 2), nullptr, 16));
  return b;
}

static FILE *ouiFile;

int main(int argc, char **argv) {
  if (argc < 2) { fprintf(stderr, "usage: replay unknown.jsonl [oui.bin]\n"); return 1; }
  FILE *f = fopen(argv[1], "r");
  if (!f) { perror(argv[1]); return 1; }
  uint32_t ouiN = 0;
  if (argc > 2) {
    if (!(ouiFile = fopen(argv[2], "rb"))) { perror(argv[2]); return 1; }
    fseek(ouiFile, 0, SEEK_END);
    ouiN = ftell(ouiFile) / OUI_REC;
  }
  auto read = [](uint32_t i, uint8_t *r) { return !fseek(ouiFile, i * OUI_REC, SEEK_SET) && fread(r, 1, OUI_REC, ouiFile) == OUI_REC; };
  std::map<std::string, int> byKind, stillUnknown;
  char buf[4096];
  int total = 0, sorted = 0, named = 0;
  while (fgets(buf, sizeof buf, f)) {
    std::string line = buf;
    std::vector<uint8_t> p = unhex(field(line, "adv")), r = unhex(field(line, "rsp"));
    p.insert(p.end(), r.begin(), r.end());          // advert then scan response, as the app reads them
    Parsed a;
    parse(p.data(), p.size(), a);
    std::string addr = field(line, "addr"), type = field(line, "addr_type");
    bool isPublic = type == "public" || type == "public-id";
    uint8_t pre[6] = {};
    if (addr.size() == 17) for (int j = 0; j < 6; j++) pre[j] = std::stoi(addr.substr(j * 3, 2), nullptr, 16);
    memcpy(a.addr, pre, 3);
    if (addr.size() == 17) dropOwnAddress(a, pre);
    Found f = look(a);
    uint16_t m = makerOf(a, f);
    Oui o = {};
    int k = classify(a, isPublic, f);
    if (ouiN && isPublic && addr.size() == 17) ouiFind(read, ouiN, pre, o);
    // As the app's add(): the register's brand fills in a missing maker, and its kind.
    if (m == NO_MAKER) m = makerOfBrand(o);
    if (k < 0 && m != NO_MAKER && RULES[m].kind != K_UNKNOWN) k = RULES[m].kind;
    char mb[OUI_NAME + 8];
    const char *mk = makerLabel(m, a.company < 0 ? 0xFFFF : a.company, a.nUuid ? a.uuids[0] : 0, o, mb, sizeof mb);
    byKind[std::string(k < 0 ? "Unknown" : KIND[k]) + (mk ? std::string(" (") + mk + ")" : "")]++;
    if (k < 0 && a.name[0]) stillUnknown[a.name]++;
    sorted += k >= 0;
    named += mk != nullptr;
    total++;
  }
  printf("%d adverts: %d sorted, %d with a maker name\n", total, sorted, named);
  for (auto &e : byKind) printf("%5d  %s\n", e.second, e.first.c_str());
  printf("\nnamed, still Unknown:\n");
  for (auto &e : stillUnknown) printf("%5d  %s\n", e.second, e.first.c_str());
}

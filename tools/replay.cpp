// Runs the app's sorting (firmware/src/sorting.h) over a log of unknown devices from the SD
// card, to see what new rules would sort. Prints the count by kind, then the names still
// Unknown.
//   c++ -O2 -std=c++17 -I firmware/src tools/replay.cpp -o build/replay
//   build/replay unknown.jsonl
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

int main(int argc, char **argv) {
  if (argc < 2) { fprintf(stderr, "usage: replay unknown.jsonl\n"); return 1; }
  FILE *f = fopen(argv[1], "r");
  if (!f) { perror(argv[1]); return 1; }
  std::map<std::string, int> byKind, stillUnknown;
  char buf[4096];
  int total = 0;
  while (fgets(buf, sizeof buf, f)) {
    std::string line = buf;
    std::vector<uint8_t> p = unhex(field(line, "adv")), r = unhex(field(line, "rsp"));
    p.insert(p.end(), r.begin(), r.end());          // advert then scan response, as the app reads them
    Parsed a;
    parse(p.data(), p.size(), a);
    int k = classify(a);
    uint8_t m = makerOf(a);
    std::string kind = k < 0 ? "Unknown" : KIND[k];
    byKind[kind + (m == NO_MAKER ? "" : std::string(" (") + MAKERS[m].name + ")")]++;
    if (k < 0 && a.name[0]) stillUnknown[a.name]++;
    total++;
  }
  printf("%d adverts\n", total);
  for (auto &e : byKind) printf("%5d  %s\n", e.second, e.first.c_str());
  printf("\nnamed, still Unknown:\n");
  for (auto &e : stillUnknown) printf("%5d  %s\n", e.second, e.first.c_str());
}

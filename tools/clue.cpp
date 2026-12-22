// What the list (firmware/src/rules.h) makes of single clues. Run by check_rules.py.
// Reads lines: N name, S 16-bit service ID, U 128-bit service ID, C company ID [data, in hex].
// Prints for each: kind|maker|the name pattern or 128-bit ID that gave the kind.
#include <stdio.h>
#include <stdlib.h>
#include "../firmware/src/sorting.h"

int main() {
  char l[300];
  while (fgets(l, sizeof l, stdin)) {
    l[strcspn(l, "\n")] = 0;
    Parsed a;
    uint8_t data[32];
    const char *v = l + 2;
    if (l[0] == 'N') snprintf(a.name, sizeof a.name, "%s", v);
    else if (l[0] == 'S') a.uuids[a.nUuid++] = strtol(v, nullptr, 16);
    else if (l[0] == 'U') snprintf(a.uuids128[a.nUuid128++], sizeof a.uuids128[0], "%s", v);
    else {
      a.company = strtol(v, nullptr, 16);
      const char *h = strlen(v) > 5 ? v + 5 : "";
      for (unsigned b; a.mlen < 32 && sscanf(h, "%2x", &b) == 1; h += 2) data[a.mlen++] = b;
      a.mdata = data;
    }
    Found f = look(a);
    const char *by = "";
    for (int i = 0; i < NRULE; i++)
      if (RULES[i].kind != K_UNKNOWN && matches(RULES[i], a)) { by = RULES[i].text; break; }
    printf("%s|%s|%s\n", f.kind < 0 ? "Unknown" : KIND[f.kind], f.maker == NO_MAKER ? "" : RULES[f.maker].maker, by);
  }
}

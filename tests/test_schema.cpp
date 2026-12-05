#include <cassert>
#include <cstdio>
#include <cstring>

#include "../components/hvac_drawer/hvac_schema.h"

using namespace hvac_drawer;

int main() {
  // 1. Parse valid hvac-tessera-v1 payload (matches ha-hvac-drawer output).
  const char *wire =
      "v1;P:s,10.50-50.50-50.20,0;P:r,85.75-15.75;"
      "S:bo,15,50,0,1;S:pu,50,50,1,0,t,3;S:ra,85,50,0;"
      "L:32,32,2,1,°C;B:90,15,3+1";
  SchemaDoc doc;
  assert(parse_hvac_schema(wire, doc));
  assert(doc.valid);
  assert(doc.pipe_count == 2);
  assert(doc.pipes[0].med == 's');
  assert(doc.pipes[0].pt_count == 3);
  assert(doc.pipes[0].pts[0].x == 10 && doc.pipes[0].pts[0].y == 50);
  assert(doc.pipes[0].flow_idx == 0);
  assert(doc.pipes[1].med == 'r');
  assert(doc.pipes[1].flow_idx == -1);

  assert(doc.symbol_count == 3);
  assert(std::strcmp(doc.symbols[1].kind, "pu") == 0);
  assert(doc.symbols[1].x == 50 && doc.symbols[1].y == 50 && doc.symbols[1].rot == 1);
  assert(doc.symbols[1].entity_idx == 0);
  assert(doc.symbols[1].act == 't');
  assert(doc.symbols[1].alarm_idx == 3);

  assert(doc.label_count == 1);
  assert(doc.labels[0].entity_idx == 2);
  assert(doc.labels[0].prec == 1);
  assert(std::strcmp(doc.labels[0].unit, "°C") == 0);

  assert(doc.bell_count == 1);
  assert(doc.bells[0].count == 2);
  assert(doc.bells[0].entity_idxs[0] == 3 && doc.bells[0].entity_idxs[1] == 1);

  // 2. State evaluation & alarm override.
  EntityState st[MAX_ENTITIES];
  st[0].present = true;
  std::strcpy(st[0].entity_id, "switch.pump");
  std::strcpy(st[0].state, "on");
  st[1].present = true;
  std::strcpy(st[1].state, "heat");
  std::strcpy(st[1].hvac_action, "heating");
  st[2].present = true;
  std::strcpy(st[2].state, "54.26");
  std::strcpy(st[2].unit, "°C");
  st[3].present = true;
  std::strcpy(st[3].state, "off");
  std::strcpy(st[3].device_class, "problem");

  assert(evaluate_symbol_look(doc.symbols[0], st) == Look::HEATING);
  assert(evaluate_symbol_look(doc.symbols[1], st) == Look::RUNNING);
  assert(evaluate_symbol_look(doc.symbols[2], st) == Look::STOPPED);

  // Trigger alarm on entity 3 -> pump look must become FAULT.
  std::strcpy(st[3].state, "on");
  assert(is_alarm_active(st[3]));
  assert(evaluate_symbol_look(doc.symbols[1], st) == Look::FAULT);

  // 3. Label formatting.
  char buf[32];
  format_label_text(doc.labels[0], st[2], buf, sizeof(buf));
  assert(std::strcmp(buf, "54.3°C") == 0);

  std::strcpy(st[2].state, "unavailable");
  format_label_text(doc.labels[0], st[2], buf, sizeof(buf));
  assert(std::strcmp(buf, "?") == 0);

  // 4. Touch hit testing (only interactive toggle symbol at 50,50 matches).
  int hit = hit_test_symbol(doc, 100, 100, 200, 200, 10, 20);
  assert(hit == 1);
  int miss = hit_test_symbol(doc, 30, 100, 200, 200, 10, 15);
  assert(miss == -1);

  // 5. Reject malformed wire strings cleanly.
  SchemaDoc bad;
  assert(!parse_hvac_schema("", bad));
  assert(!parse_hvac_schema("v2;S:pu,50,50,0", bad));
  assert(!parse_hvac_schema("v1;X:1,2", bad));
  assert(!parse_hvac_schema("v1;P:s,10.20", bad));
  assert(!parse_hvac_schema("v1;S:pu,101,50,0", bad));
  assert(!parse_hvac_schema("v1;S:pu,50,50,0,z", bad));
  assert(!parse_hvac_schema("v1;S:pu,50,50,0,0,p", bad));
  assert(!parse_hvac_schema("v1;B:10,10,z", bad));
  // 9-point pipe must be rejected; split 8+3 segments must pass.
  assert(!parse_hvac_schema("v1;P:s,0.10-10.20-20.10-30.20-40.10-50.20-60.10-70.20-80.10", bad));
  SchemaDoc split_ok;
  assert(parse_hvac_schema("v1;P:s,0.10-10.20-20.10-30.20-40.10-50.20-60.10-70.20;P:s,70.20-80.10-90.20", split_ok));
  assert(split_ok.pipe_count == 2 && split_ok.pipes[0].pt_count == 8 && split_ok.pipes[1].pt_count == 3);

  std::printf("test_schema: all assertions passed\n");
  return 0;
}

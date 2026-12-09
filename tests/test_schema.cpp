#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <set>
#include <sstream>
#include <string>

#include "../components/hvac_drawer/hvac_schema.h"

using namespace hvac_drawer;

namespace {

std::string read_file(const char *name) {
  const char *prefixes[] = {"", "../"};
  for (const char *pre : prefixes) {
    std::ifstream in(std::string(pre) + name);
    if (in) {
      std::stringstream ss;
      ss << in.rdbuf();
      return ss.str();
    }
  }
  return "";
}

// The `memory:` of the first tile in tessera-plugin.yaml.
int manifest_memory() {
  std::string y = read_file("tessera-plugin.yaml");
  size_t at = y.find("memory:");
  if (at == std::string::npos) return -1;
  return std::atoi(y.c_str() + at + 7);
}

}  // namespace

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
  std::strcpy(st[1].entity_id, "climate.boiler");
  std::strcpy(st[1].state, "heat");
  std::strcpy(st[1].hvac_action, "heating");
  st[2].present = true;
  std::strcpy(st[2].entity_id, "sensor.supply_temp");
  std::strcpy(st[2].state, "54.26");
  std::strcpy(st[2].unit, "°C");
  st[3].present = true;
  std::strcpy(st[3].entity_id, "binary_sensor.pump_fault");
  std::strcpy(st[3].state, "off");
  std::strcpy(st[3].device_class, "problem");

  assert(evaluate_symbol_look(doc.symbols[0], st) == Look::HEATING);
  assert(evaluate_symbol_look(doc.symbols[1], st) == Look::RUNNING);
  assert(evaluate_symbol_look(doc.symbols[2], st) == Look::STOPPED);

  // Trigger alarm on entity 3 -> pump look must become FAULT.
  std::strcpy(st[3].state, "on");
  assert(is_alarm_active(st[3]));
  assert(evaluate_symbol_look(doc.symbols[1], st) == Look::FAULT);

  // TES-01: binary_sensor without problem device_class must NOT trigger alarm.
  EntityState plain_bs{};
  plain_bs.present = true;
  std::strcpy(plain_bs.entity_id, "binary_sensor.flow_switch");
  std::strcpy(plain_bs.state, "on");
  assert(!is_alarm_active(plain_bs));

  std::strcpy(plain_bs.device_class, "running");
  assert(!is_alarm_active(plain_bs));

  const char *problem_classes[] = {"problem", "safety", "smoke", "gas", "moisture", "heat"};
  for (const char *dc : problem_classes) {
    std::strcpy(plain_bs.device_class, dc);
    assert(is_alarm_active(plain_bs));
  }
  std::strcpy(plain_bs.state, "off");
  assert(!is_alarm_active(plain_bs));

  // Non-binary_sensor entities must not trigger alarm even with state "on" or "fault".
  EntityState non_bs{};
  non_bs.present = true;
  std::strcpy(non_bs.entity_id, "switch.pump");
  std::strcpy(non_bs.state, "on");
  std::strcpy(non_bs.device_class, "problem");
  assert(!is_alarm_active(non_bs));

  EntityState fault_sensor{};
  fault_sensor.present = true;
  std::strcpy(fault_sensor.entity_id, "sensor.boiler_status");
  std::strcpy(fault_sensor.state, "fault");
  assert(!is_alarm_active(fault_sensor));

  // TES-02: Climate state=="heat"/"cool" with hvac_action=="idle" or empty must be STOPPED.
  std::strcpy(st[1].hvac_action, "idle");
  assert(evaluate_symbol_look(doc.symbols[0], st) == Look::STOPPED);
  st[1].hvac_action[0] = '\0';
  assert(evaluate_symbol_look(doc.symbols[0], st) == Look::STOPPED);
  std::strcpy(st[1].state, "cool");
  std::strcpy(st[1].hvac_action, "cooling");
  assert(evaluate_symbol_look(doc.symbols[0], st) == Look::COOLING);
  std::strcpy(st[1].hvac_action, "idle");
  assert(evaluate_symbol_look(doc.symbols[0], st) == Look::STOPPED);
  std::strcpy(st[1].hvac_action, "defrosting");
  assert(evaluate_symbol_look(doc.symbols[0], st) == Look::COOLING);
  std::strcpy(st[1].state, "heat");
  std::strcpy(st[1].hvac_action, "heating");

  // TES-02: Positive numeric sensor must NOT automatically evaluate to RUNNING.
  SymbolRec temp_sym{};
  temp_sym.entity_idx = 2;
  assert(evaluate_symbol_look(temp_sym, st) == Look::STOPPED);

  // TES-02: binary_sensor directly bound to symbol (problem class -> FAULT, plain -> RUNNING).
  st[4].present = true;
  std::strcpy(st[4].entity_id, "binary_sensor.pump_run");
  std::strcpy(st[4].state, "on");
  SymbolRec bs_sym{};
  bs_sym.entity_idx = 4;
  assert(evaluate_symbol_look(bs_sym, st) == Look::RUNNING);
  std::strcpy(st[4].device_class, "problem");
  assert(evaluate_symbol_look(bs_sym, st) == Look::FAULT);

  // TES-03: Symbol rotation helpers.
  assert(symbol_rotation_deg(0) == 0);
  assert(symbol_rotation_deg(1) == 90);
  assert(symbol_rotation_deg(2) == 180);
  assert(symbol_rotation_deg(3) == 270);
  int bw = 0, bh = 0;
  symbol_box_dimensions(0, 24, bw, bh);
  assert(bw == 28 && bh == 24);
  symbol_box_dimensions(1, 24, bw, bh);
  assert(bw == 24 && bh == 28);
  symbol_box_dimensions(2, 24, bw, bh);
  assert(bw == 28 && bh == 24);
  symbol_box_dimensions(3, 24, bw, bh);
  assert(bw == 24 && bh == 28);

  // TES-04: Pipe flow evaluation.
  assert(evaluate_pipe_flow(doc.pipes[0], st) == PipeFlow::FLOWING);  // switch.pump == "on"
  assert(evaluate_pipe_flow(doc.pipes[1], st) == PipeFlow::NONE);     // unbound pipe
  std::strcpy(st[0].state, "off");
  assert(evaluate_pipe_flow(doc.pipes[0], st) == PipeFlow::IDLE);
  std::strcpy(st[0].state, "unavailable");
  assert(evaluate_pipe_flow(doc.pipes[0], st) == PipeFlow::UNAVAILABLE);
  std::strcpy(st[0].state, "on");

  PipeRec num_pipe{};
  num_pipe.flow_idx = 2;  // sensor.supply_temp == "54.26"
  assert(evaluate_pipe_flow(num_pipe, st) == PipeFlow::FLOWING);
  std::strcpy(st[2].state, "0");
  assert(evaluate_pipe_flow(num_pipe, st) == PipeFlow::IDLE);
  std::strcpy(st[2].state, "54.26");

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

  // 6. Issue #3, rule 10: every symbol's short mark is a translation key present in en.json and hu.json.
  {
    const char *kinds[] = {"bo", "hp", "eh", "pv", "tk", "pu", "v2", "v3", "ra", "fh",
                           "mf", "fn", "dm", "ch", "hx", "fl", "sn", "ct", "mt", "zz"};
    std::string en = read_file("translations/en.json");
    std::string hu = read_file("translations/hu.json");
    assert(!en.empty() && !hu.empty());
    std::set<std::string> keys;
    for (const char *k : kinds) {
      char kind[3] = {k[0], k[1], '\0'};
      std::string key = symbol_text_key(kind);
      assert(key.rfind("sym_", 0) == 0);
      keys.insert(key);
      std::string quoted = "\"" + key + "\":";
      assert(en.find(quoted) != std::string::npos);
      assert(hu.find(quoted) != std::string::npos);
    }
    assert(keys.size() == 20);  // 19 kinds + sym_unknown, all distinct
    char unknown[3] = {'z', 'z', '\0'};
    assert(std::strcmp(symbol_text_key(unknown), "sym_unknown") == 0);
  }

  // 7. Issue #3, rule 1: media are told apart by tone and by dash, never by colour alone.
  assert(medium_style('s').tone == MediumTone::ALERT && !medium_style('s').dashed);
  assert(medium_style('r').tone == MediumTone::ACCENT && medium_style('r').dashed);
  assert(medium_style('c').dashed && medium_style('e').dashed);
  assert(!medium_style('w').dashed && !medium_style('d').dashed && !medium_style('g').dashed);
  {
    // Any two media with the same tone differ in dash (supply/return, DHW/circulation, cold/return).
    assert(medium_style('d').tone == medium_style('c').tone && medium_style('d').dashed != medium_style('c').dashed);
    assert(medium_style('w').tone == medium_style('r').tone && medium_style('w').dashed != medium_style('r').dashed);
  }

  // 8. Issue #3, rule 7: the view sees a changed schema without keeping a copy of it.
  assert(schema_fingerprint(wire) == schema_fingerprint(wire));
  assert(schema_fingerprint(wire) != schema_fingerprint("v1;S:pu,50,50,0"));
  assert(schema_fingerprint("") != SchemaFingerprint{});  // an empty option still counts as a change at start

  // 9. Issue #3, rule 8: capacities and an honest `memory` (at least the estimate, at most 16384 B).
  static_assert(MAX_PIPES == 16 && MAX_SYMBOLS == 16, "capacities of issue #3");
  {
    std::string many = "v1";
    for (int i = 0; i < MAX_SYMBOLS + 4; ++i) many += ";S:pu,50,50,0";
    for (int i = 0; i < MAX_PIPES + 4; ++i) many += ";P:s,10.10-20.20";
    SchemaDoc capped;
    assert(parse_hvac_schema(many.c_str(), capped));
    assert(capped.symbol_count == MAX_SYMBOLS && capped.pipe_count == MAX_PIPES);
  }
  int estimate = estimated_view_bytes();
  int memory = manifest_memory();
  std::printf("test_schema: estimated tile memory %d B (manifest memory: %d B)\n", estimate, memory);
  assert(memory >= estimate);
  assert(memory <= 16384);

  std::printf("test_schema: all assertions passed\n");
  return 0;
}

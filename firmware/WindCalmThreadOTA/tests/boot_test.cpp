#include "../main/BootValidation.h"
#include <cassert>
#include <cstdio>
using namespace windcalm_ota;
int main() {
  { // Healthy image on an attached Thread node is confirmed at once.
    BootValidation v; assert(v.tick(1000, true, true, true) == BootDecision::Confirm); }
  { // Never-commissioned node: no Thread dataset, local health suffices.
    BootValidation v; assert(v.tick(1000, true, false, false) == BootDecision::Confirm); }
  { // No local progress within 60 s: rollback, as in releases <= 40006.
    BootValidation v;
    assert(v.tick(59999, false, true, true) == BootDecision::Wait);
    assert(v.tick(60000, false, true, true) == BootDecision::Rollback); }
  { // Local health but Thread never re-attaches: wait, then rollback at 300 s.
    BootValidation v;
    assert(v.tick(20000, true, true, false) == BootDecision::Wait);
    assert(v.tick(120000, true, true, false) == BootDecision::Wait);
    assert(v.tick(299999, true, true, false) == BootDecision::Wait);
    assert(v.tick(300000, true, true, false) == BootDecision::Rollback); }
  { // Thread attaches after local health; a transient local dip is tolerated
    // within the Thread window but confirmation still needs current health.
    BootValidation v;
    assert(v.tick(15000, true, true, false) == BootDecision::Wait);
    assert(v.tick(70000, false, true, true) == BootDecision::Wait);
    assert(v.tick(90000, true, true, true) == BootDecision::Confirm); }
  { // Dataset present but local health lost after it was seen: still bounded.
    BootValidation v;
    assert(v.tick(10000, true, true, false) == BootDecision::Wait);
    assert(v.tick(300000, false, true, true) == BootDecision::Rollback); }
  puts("Boot validation: local deadline, Thread re-attachment and bounded rollback passed");
}

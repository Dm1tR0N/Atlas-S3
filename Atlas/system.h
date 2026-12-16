#include "base.h"
#include "storage.h"
#include "view.h"
SET_LOOP_TASK_STACK_SIZE(32768);
void paint();
void action(char k);
#include "buttons.h"
uint32_t deadline;
extern "C" void atlas_exec(const char *, void *, size_t);
extern "C" int atlas_expired() { return int32_t(millis() - deadline) >= 0; }
extern "C" void atlas_output(const char *s, size_t n) {
  if (n < 8192 && body.length() + n < 8192)
    body.concat(s, n);
}
void python(const char *s) {
  Buffer heap;
  body = "";
  if (!heap.alloc(196608)) {
    body = "PSRAM ERROR";
    return;
  }
  deadline = millis() + 1500;
  atlas_exec(s, heap.p, heap.len);
  if (!body.length())
    body = "OK";
}
#include "ui.h"

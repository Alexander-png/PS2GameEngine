#include <assert.h>
#include <libpad.h>
#include "browser.h"
int main(void) {
    unsigned chord = PAD_L1 | PAD_R1 | PAD_START | PAD_SELECT;
    for (int i=0;i<80;i++) assert(!browserHold(1,chord));
    assert(!browserHold(1,0));
    for (int i=0;i<80;i++) assert(!browserHold(1,chord ^ PAD_SELECT));
    for (int i=0;i<59;i++) assert(!browserHold(1,chord));
    assert(!browserHold(0,0));
    for (int i=0;i<80;i++) assert(!browserHold(1,chord));
    assert(!browserHold(1,0));
    for (int i=0;i<59;i++) assert(!browserHold(1,chord));
    assert(!browserHold(1,chord ^ PAD_R1));
    for (int i=0;i<59;i++) assert(!browserHold(1,chord));
    assert(browserHold(1,chord));
}

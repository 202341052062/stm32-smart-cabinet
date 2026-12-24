#include <assert.h>
#include <stdio.h>
#include "fuzzy.h"

static Fuzzy_Result evaluate(Fuzzy_Input x) {
    Fuzzy_Result r = {0};
    Fuzzy_Eval(&x, &r);
    assert(r.risk <= 100 && r.src <= FZ_SRC_ARMED);
    assert(r.w[0] + r.w[1] + r.w[2] == 100);
    assert(r.mem[0] + r.mem[1] + r.mem[2] == 100);
    assert(r.level == (r.risk >= 65 ? FZ_DANGER : r.risk >= 35 ? FZ_WARN : FZ_NORMAL));
    return r;
}

int main(void) {
    Fuzzy_Input x = {0};
    x.env_valid = 1;
    x.tlo = 100; x.thi = 300; x.temp_x10 = 200;
    x.hlo = 30; x.hhi = 70; x.humi = 50;
    x.ms = 50; x.ma = 50;
    x.armed = 1;
    Fuzzy_Result r = evaluate(x);
    assert(r.risk == 0);
    printf("armed weights %d/%d/%d\n", r.w[0], r.w[1], r.w[2]);
    x.armed = 0;
    x.door = 1; x.auth_door = 1; x.card = FZ_CARD_OK;
    r = evaluate(x);
    printf("disarmed weights %d/%d/%d; authorized door: %d\n", r.w[0],r.w[1],r.w[2],r.risk);
    assert(r.level == FZ_NORMAL && r.fr[4] == 15);
    x.intrusion = 1; x.armed = 1; x.auth_door = 0;
    r = evaluate(x);
    printf("intrusion flag: %d\n", r.risk);
    assert(r.risk >= 90 && r.src == FZ_SRC_DOOR);
    x.intrusion = 0; x.door = 0; x.card = FZ_CARD_NONE;
    x.vib = 1;
    assert(evaluate(x).risk >= 55);
    x.vib = 0;
    x.temp_x10 = 500; x.env_valid = 0;
    r = evaluate(x); assert(r.fr[0] == 0);
    x.smoke = 100;
    r = evaluate(x); assert(r.fr[2] == 100);
    x.env_valid = 1; x.temp_x10 = 200;
    /* Separate current-card status from the historical deny counter.
     * The sweep below varies them together and cannot isolate these rules. */
    x.smoke = 0;
    x.card = FZ_CARD_DENY;
    x.deny_cnt = 0;
    assert(evaluate(x).risk >= 60);
    x.card = FZ_CARD_NONE;
    x.deny_cnt = 2;
    assert(evaluate(x).risk >= 85);
    x.deny_cnt = 0;
    assert(evaluate(x).risk == 0);

    /* Different mechanisms: single-factor floor vs. event override. */
    x.smoke = 100;
    r = evaluate(x);
    assert(r.fr[2] == 100 && r.mod[0] == 90 && r.risk == 76);
    assert(r.src == FZ_SRC_SMOKE);
    x.intrusion = x.door = 1;
    r = evaluate(x);
    assert(r.risk == 90 && r.fr[4] == 100);
    assert(r.src == FZ_SRC_SMOKE);  /* equal maxima, first index wins */
    x.intrusion = x.door = 0;
    x.smoke = 0;
    puts("independent card checks and tied maxima: passed");
    unsigned cases = 0;
    for (int armed = 0; armed <= 1; ++armed)
        for (int smoke = 0; smoke <= 100; ++smoke)
            for (int denied = 0; denied <= 3; ++denied) {
                x.armed = (u8)armed;
                x.smoke = (s16)smoke;
                x.deny_cnt = (u8)denied;
                x.card = denied ? FZ_CARD_DENY : FZ_CARD_NONE;
                r = evaluate(x);
                if (denied >= 2) assert(r.risk >= 85);
                if (denied == 1) assert(r.risk >= 60);
                ++cases;
            }
    printf("%u synthetic combinations passed\n", cases);
    return 0;
}

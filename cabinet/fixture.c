/* 作品集整理阶段新增。离线测试夹具，仅生成合成记录。 */
#include "fuzzy.h"
#include <stdio.h>
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif

static void emit(const char *tag, Fuzzy_Input in) {
    Fuzzy_Result out = {0};
    Fuzzy_Eval(&in, &out);
    int t = in.env_valid ? in.temp_x10 : 0;
    int h = in.env_valid ? in.humi : 0;
    printf("#T,t=%d.%d,h=%d.0,s=%d,a=%d,d=%d,v=%d,p=%d,i=%d,b=%d,"
           "lv=%d,rs=%d,sc=%d,lk=0,fn=0\r\n",
           t/10, t%10, h, in.smoke, in.airq, in.door, in.vib, in.pir,
           in.intrusion, out.level != FZ_NORMAL, out.level, out.risk, out.src);
    fprintf(stderr, "%s %d %d %d %d %d\n", tag, out.risk, out.level,
            out.src, out.fr[0], out.fr[1]);
}

int main(void) {
#ifdef _WIN32
    if (_setmode(_fileno(stdout), _O_BINARY) == -1) return 1;
#endif
    Fuzzy_Input base = {0};
    base.armed = base.env_valid = 1;
    base.tlo = 100;
    base.thi = 300;
    base.temp_x10 = 200;
    base.hlo = 30;
    base.hhi = 70;
    base.humi = base.ms = base.ma = 50;
    Fuzzy_Input in = base;
    emit("normal", in);
    in.temp_x10 = 296;
    emit("low34", in);
    in.temp_x10 = 298;
    emit("warn35", in);
    in.temp_x10 = 332;
    emit("warn64", in);
    in.temp_x10 = 333;
    emit("high65", in);
    in.env_valid = 0;
    in.humi = 95;
    emit("invalid", in);
    in.smoke = 100;
    emit("smoke", in);
    in = base;
    in.vib = 1;
    emit("vibration", in);
    in = base;
    in.armed = 0;
    in.door = in.auth_door = 1;
    in.card = FZ_CARD_OK;
    emit("authorized", in);
    in = base;
    in.door = in.intrusion = 1;
    emit("door", in);
    in.smoke = 100;
    emit("combined", in);
    emit("reset", base);
    return fflush(stdout) || ferror(stdout) || ferror(stderr);
}

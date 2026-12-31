#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#define k_ticks_to_ms_floor64(t) ((t)*1000/32768)
#include "../src/kyria_time.h"

int main(void) {
    int64_t start[KYRIA_POSITION_COUNT]={0};
    for (int tick=0;tick<32768;tick++) {
        for (int ms=249;ms<=281;ms++) {
            int64_t delta = (ms*32768+999)/1000;
            int64_t down=edge_time(start,LT5,true,tick);
            assert(edge_time(start,LT5,false,tick+delta)-down == ms);
            assert(edge_time(start,LT5,false,tick+delta-1)-down == ms-1);
        }
    }
    puts("Elapsed duration verified across all 32768 clock phases");
}

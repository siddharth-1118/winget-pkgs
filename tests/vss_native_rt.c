#include <stdint.h>
#include <stdio.h>

extern void __main__(void);

void __vss_say_i64(int64_t v) {
    printf("%lld\n", (long long)v);
}

void __vss_say_u64(uint64_t v) {
    printf("%llu\n", (unsigned long long)v);
}

void __vss_say_f64(double v) {
    printf("%g\n", v);
}

void __vss_say_bool(uint8_t v) {
    printf("%s\n", v ? "yes" : "no");
}

int main(void) {
    __main__();
    return 0;
}

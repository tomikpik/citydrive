#ifndef CITYDRIVE_FRONT_H
#define CITYDRIVE_FRONT_H
/* The program is longer than one code resource of 64 KB may be. The pictures and the car are the first
 * part; everything around them (display, menu, log) lies in a second one: its functions need a
 * prototype with FRONT. The compiler makes calls between the two that reach everywhere. In functions of
 * the second part no "static const" tables, only outside: this compiler looks for them in the wrong
 * place ("lea n(%a5)" with n > 0). */
#ifdef CITY_PALM
#define FRONT __attribute__((section("front")))
#else
#define FRONT
#endif
#endif

/* There is no C library in the browser version. What must not happen stops it. */
#undef assert
#define assert(x) ((x) ? (void)0 : __builtin_trap())

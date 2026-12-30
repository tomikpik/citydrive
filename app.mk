APP_NAME := CityDrive
CREATOR := M1Cv
DB_VERSION := 13
CPPFLAGS += -DCITY_PALM
# Never add -fomit-frame-pointer: this compiler then reads the arguments of every
# function that uses global variables 4 bytes off.
CFLAGS := -O2 -fno-gcse -g -Wall
# Two parts of up to 64 KB: sections.def and src/front.h. More than 32 KB in the first: see
# mk/palm-app.mk. Every .c file must be listed.
# A short call reaches 32 KB. This order (scripts/link_order.py finds one from the calls in the object files) keeps
# all of them below 29 KB, with the libraries in the middle. What street.c needs of ground.c and car.c is still
# farther away: it calls them through streetFar.
# The start code and its library, which call each other, first of all.
LINK_START = $(OUT)/obj/start.c.o $(OUT)/sections.o -lcrt
LINK_FIRST := car mq ground colors town near trap auto fast
# All the arithmetic of libgcc now: what only the later files need would land behind
# them, too far from the rest of libgcc.
LINK_LIBS := -Wl,-u,__divsi3,-u,__modsi3,-u,__umodsi3,-u,__udivsi3,-u,__mulsi3 -lgcc
# The second part has more than 32 KB, too: main.c, which calls everything, in its middle. Calls from
# the first part into it are 32 bits long; the linker refuses a short one that is too far.
SECTION_SIZE := 40000
LINK_LAST := paint photo street crash gfx timer watch log props art main world title sound inverse
# The second part: every call from it into the first must reach all 64 KB.
FAR_FILES := start main sound title world props gfx log timer art crash
# Outside of the pictures small is better than fast.
%/main.c.o %/log.c.o %/title.c.o %/watch.c.o %/sound.c.o %/art.c.o %/world.c.o: CFLAGS := -Os -fno-gcse -g -Wall
LDFLAGS += -Wl,-T,/usr/m68k-palmos/lib/text_64k

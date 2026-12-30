/* The inner parts of street.c in assembly: what is seen, windows, marks, the grain of the ground. The
 * same in C stands in street.c, for the tests on the host. A file of its own behind near.c: with it street.c would
 * reach too far (app.mk). Global variables are reached from A5 as the compiler does it. */
#include "city.h"
#ifdef CITY_PALM
/* ---- four corners of a square on the ground ---- */
__asm__("
    .text
    .even
    .globl StreetSquare
StreetSquare:
    moveml %d3-%d7/%a2-%a4,%sp@-
    moveal %sp@(40),%a0
    movel  %a0@+,%d4
    movel  %a0@,%d5
    moveal %sp@(44),%a0
    movel  %a0@+,%d6
    movel  %a0@,%d7
    moveal %sp@(48),%a1
    moveal %sp@(36),%a0
    moveaw #32767,%a2
    moveaw #-32767,%a3
    subal  %a4,%a4
    movew  %a2,%d2
    moveq  #0,%d3
    movel  %d4,%d0
    subl   %d7,%d0
    movel  %d5,%d1
    subl   %d6,%d1
    bsrs   Ssq_corner
    movel  %d4,%d0
    addl   %d6,%d0
    movel  %d5,%d1
    subl   %d7,%d1
    bsrs   Ssq_corner
    movel  %d4,%d0
    addl   %d7,%d0
    movel  %d5,%d1
    addl   %d6,%d1
    bsrs   Ssq_corner
    movel  %d4,%d0
    subl   %d6,%d0
    movel  %d5,%d1
    addl   %d7,%d1
    bsrs   Ssq_corner
    moveal %sp@(52),%a0
    movew  %a2,%a0@+
    movew  %a3,%a0@+
    movew  %d2,%a0@+
    movew  %d3,%a0@+
    movew  %a4,%a0@
    moveml %sp@+,%d3-%d7/%a2-%a4
    rts
Ssq_corner:
    movel  %d0,%a0@+
    movel  %d1,%a0@+
    cmpil  #4096,%d1
    blts   Ssq_behind
    lsrl   #6,%d1
    andiw  #0xFFFE,%d1
    movew  %a1@(0,%d1:w),%d1
    movew  %d1,%a0@(8)
    cmpw   %d2,%d1
    bges   Ssq_a
    movew  %d1,%d2
Ssq_a:
    cmpw   %d3,%d1
    bles   Ssq_b
    movew  %d1,%d3
Ssq_b:
    asrl   #5,%d0
    muls   %d1,%d0
    addl   %d0,%d0
    swap   %d0
    addiw  #80,%d0
    cmpw   %a2,%d0
    bges   Ssq_c
    moveaw %d0,%a2
Ssq_c:
    cmpw   %a3,%d0
    bles   Ssq_d
    moveaw %d0,%a3
Ssq_d:
    muls   streetUp@END.w(%a5),%d1
    addl   %d1,%d1
    swap   %d1
    addw   streetHorizon@END.w(%a5),%d1
    movew  %d0,%a0@+
    movew  %d1,%a0@+
    movew  %d0,%a0@
    lea    %a0@(6),%a0
    rts
Ssq_behind:
    clrw   %a0@(8)
    lea    %a0@(10),%a0
    moveaw #1,%a4
    rts
");
/* ---- the corners of a mark on the road ---- */
__asm__("
    .text
    .even
    .globl StreetMark
StreetMark:
    moveml %d3-%d7/%a2,%sp@-
    moveal %sp@(28),%a0
    movel  %a0@+,%d6
    movel  %a0@,%d7
    moveal %sp@(32),%a1
    moveal %sp@(36),%a0
    moveal %sp@(40),%a2
    movew  %sp@(44),%d4
    moveq  #1,%d5
    movel  %d6,%d0
    subl   %a1@(8),%d0
    movel  %d7,%d1
    subl   %a1@(12),%d1
    bsrs   Smk_point
    movel  %d6,%d0
    addl   %a1@,%d0
    movel  %d7,%d1
    addl   %a1@(4),%d1
    bsrs   Smk_point
    movel  %d6,%d0
    addl   %a1@(8),%d0
    movel  %d7,%d1
    addl   %a1@(12),%d1
    bsrs   Smk_point
    movel  %d6,%d0
    subl   %a1@,%d0
    movel  %d7,%d1
    subl   %a1@(4),%d1
    bsrs   Smk_point
    movew  %d5,%d0
    moveml %sp@+,%d3-%d7/%a2
    rts
Smk_point:
    cmpil  #4096,%d1
    blts   Smk_behind
    lsrl   #6,%d1
    andiw  #0xFFFE,%d1
    movew  %a2@(0,%d1:w),%d1
    asrl   #5,%d0
    muls   %d1,%d0
    addl   %d0,%d0
    swap   %d0
    addiw  #80,%d0
    movew  %d0,%a0@+
    movew  %d1,%d3
    muls   streetUp@END.w(%a5),%d1
    addl   %d1,%d1
    swap   %d1
    addw   streetHorizon@END.w(%a5),%d1
    tstw   %d4
    beqs   Smk_flat
    mulu   %d4,%d3
    swap   %d3
    subw   %d3,%d1
Smk_flat:
    movew  %d1,%a0@+
    rts
Smk_behind:
    clrw   %d5
    rts
");
/* ---- is an area behind nearer walls? ---- */
__asm__("
    .text
    .even
    .globl StreetHidden
StreetHidden:
    movew  %sp@(4),%d0
    bpls   Shd_a
    clrw   %d0
Shd_a:
    movew  %sp@(6),%d1
    cmpiw  #160,%d1
    bles   Shd_b
    movew  #160,%d1
Shd_b:
    subqw  #1,%d1
    cmpw   %d0,%d1
    blts   Shd_yes
    lsrw   #3,%d0
    lsrw   #3,%d1
    subw   %d0,%d1
    addw   %d0,%d0
    addw   %d0,%d0
    lea    streetCov@END.w(%a5),%a0
    addaw  %d0,%a0
    movew  %sp@(8),%d0
    bpls   Shd_c
    clrw   %d0
Shd_c:
    moveaw %d0,%a1
    movew  %sp@(10),%d0
    cmpiw  #160,%d0
    bles   Shd_d
    movew  #160,%d0
Shd_d:
    cmpw   %a1,%d0
    bles   Shd_yes
Shd_loop:
    cmpaw  %a0@+,%a1
    blts   Shd_no
    cmpw   %a0@+,%d0
    bgts   Shd_no
    dbra   %d1,Shd_loop
Shd_yes:
    moveq  #1,%d0
    rts
Shd_no:
    moveq  #0,%d0
    rts
");
/* ---- a wall covers what is behind it ---- d0 d5 upper and lower edge, 16.16, at that end of
 * a column where it covers less; d6 d7 their steps from column to column */
__asm__("
    .text
    .even
    .globl StreetCover
StreetCover:
    moveml %d3-%d7,%sp@-
    moveal %sp@(24),%a0
    moveal %sp@(28),%a1
    movew  %a0@(8),%d0
    movew  %a1@(8),%d1
    movew  %d1,%d2
    subw   %d0,%d2
    cmpiw  #8,%d2
    blts   Scv_end
    moveq  #0,%d3
    tstw   %d0
    bmis   Scv_a
    movew  %d0,%d3
    addqw  #8,%d3
    asrw   #3,%d3
Scv_a:
    moveq  #20,%d4
    cmpiw  #160,%d1
    bgts   Scv_b
    movew  %d1,%d4
    subqw  #1,%d4
    asrw   #3,%d4
Scv_b:
    subw   %d3,%d4
    bles   Scv_end
    movew  #32000,%d5
    cmpiw  #250,%d2
    bgts   Scv_c
    movew  %d2,%d5
    lslw   #7,%d5
Scv_c:
    movew  %a1@(14),%d6
    subw   %a0@(14),%d6
    movew  %a1@(10),%d7
    subw   %a0@(10),%d7
    cmpw   %d5,%d6
    bges   Scv_end
    cmpw   %d5,%d7
    bges   Scv_end
    negw   %d5
    cmpw   %d5,%d6
    bles   Scv_end
    cmpw   %d5,%d7
    bgts   Scv_go
Scv_end:
    moveml %sp@+,%d3-%d7
    rts
Scv_go:
    extl   %d6
    lsll   #8,%d6
    divs   %d2,%d6
    extl   %d7
    lsll   #8,%d7
    divs   %d2,%d7
    movew  %d3,%d5
    lslw   #3,%d5
    subw   %d0,%d5
    movew  %d5,%d0
    muls   %d6,%d0
    lsll   #8,%d0
    movew  %a0@(14),%d1
    addqw  #2,%d1
    swap   %d1
    clrw   %d1
    addl   %d1,%d0
    muls   %d7,%d5
    lsll   #8,%d5
    movew  %a0@(10),%d1
    subqw  #1,%d1
    swap   %d1
    clrw   %d1
    addl   %d1,%d5
    moveq  #11,%d1
    extl   %d6
    lsll   %d1,%d6
    bmis   Scv_d
    addl   %d6,%d0
Scv_d:
    extl   %d7
    lsll   %d1,%d7
    bpls   Scv_e
    addl   %d7,%d5
Scv_e:
    lea    streetCov@END.w(%a5),%a1
    addw   %d3,%d3
    addw   %d3,%d3
    addaw  %d3,%a1
    subqw  #1,%d4
Scv_loop:
    movel  %d0,%d1
    swap   %d1
    movel  %d5,%d2
    swap   %d2
    addl   %d6,%d0
    addl   %d7,%d5
    cmpw   %d2,%d1
    bges   Scv_next
    cmpw   %a1@(2),%d1
    bgts   Scv_apart
    cmpw   %a1@,%d2
    blts   Scv_apart
    cmpw   %a1@,%d1
    bges   Scv_f
    movew  %d1,%a1@
Scv_f:
    cmpw   %a1@(2),%d2
    bles   Scv_next
    movew  %d2,%a1@(2)
Scv_next:
    addql  #4,%a1
    dbra   %d4,Scv_loop
    braw   Scv_end
Scv_apart:
    movew  %d2,%d3
    subw   %d1,%d3
    addw   %a1@,%d3
    subw   %a1@(2),%d3
    bles   Scv_next
    movew  %d1,%a1@
    movew  %d2,%a1@(2)
    bras   Scv_next
");
/* ---- the walls of a box that face the camera ---- and, if asked, are not hidden: their number.
 * -1: one of them reaches behind the near plane, nothing of that is done here */
__asm__("
    .text
    .even
    .globl StreetFaces
StreetFaces:
    moveml %a2-%a3,%sp@-
    moveal %sp@(12),%a0
    moveal %sp@(16),%a1
    movew  %sp@(24),%d1
    movew  %sp@(22),%d0
    moveq  #0,%d2
    lea    %a1@,%a2
    lea    %a1@(18),%a3
    cmpw   %d1,%d0
    bgts   Sfc_one
    negw   %d1
    cmpw   %d1,%d0
    bges   Sfc_x
    moveq  #1,%d2
    lea    %a1@(36),%a2
    lea    %a1@(54),%a3
Sfc_one:
    bsrs   Sfc_do
    movew  %sp@(24),%d1
    negw   %d1
Sfc_x:
    movew  %sp@(20),%d0
    moveq  #3,%d2
    lea    %a1@(18),%a2
    lea    %a1@(36),%a3
    cmpw   %d1,%d0
    blts   Sfc_two
    negw   %d1
    cmpw   %d1,%d0
    bles   Sfc_count
    moveq  #2,%d2
    lea    %a1@(54),%a2
    lea    %a1@,%a3
Sfc_two:
    bsrs   Sfc_do
Sfc_count:
    movel  %a0,%d1
    subl   %sp@(12),%d1
    moveq  #0,%d0
    tstw   %d1
    beqs   Sfc_end
    moveq  #1,%d0
    cmpiw  #46,%d1
    beqs   Sfc_end
    moveq  #2,%d0
Sfc_end:
    moveml %sp@+,%a2-%a3
    rts
Sfc_do:
    tstw   %a2@(16)
    beqw   Sfc_behind
    tstw   %a3@(16)
    beqw   Sfc_cut
    movew  %a3@(8),%d0
    bles   Sfc_none
    movew  %a2@(8),%d1
    cmpw   %d1,%d0
    bles   Sfc_none
    cmpiw  #160,%d1
    bges   Sfc_none
    movel  %a2@+,%a0@+
    movel  %a2@+,%a0@+
    movel  %a2@+,%a0@+
    movel  %a2@+,%a0@+
    movew  %a2@,%a0@+
    movel  %a3@+,%a0@+
    movel  %a3@+,%a0@+
    movel  %a3@+,%a0@+
    movel  %a3@+,%a0@+
    movew  %a3@,%a0@+
    movel  %a2@(-16),%a0@+
    movel  %a2@(-12),%a0@+
    lslw   #8,%d2
    movew  %d2,%a0@+
    tstw   %sp@(30)
    beqs   Sfc_none
    movel  %a0,%sp@-
    movew  %a2@(-6),%d2
    movew  %a3@(-6),%d1
    cmpw   %d1,%d2
    bges   Sfc_low
    movew  %d1,%d2
Sfc_low:
    addqw  #1,%d2
    movew  %d2,%sp@-
    movew  %a2@(-2),%d2
    movew  %a3@(-2),%d1
    cmpw   %d1,%d2
    bles   Sfc_high
    movew  %d1,%d2
Sfc_high:
    subqw  #1,%d2
    movew  %d2,%sp@-
    movew  %a3@(-8),%sp@-
    movew  %a2@(-8),%sp@-
    bsrw   StreetHidden
    addql  #8,%sp
    moveal %sp@+,%a0
    moveal %sp@(20),%a1
    tstw   %d0
    beqs   Sfc_none
    lea    %a0@(-46),%a0
Sfc_none:
    rts
Sfc_behind:
    tstw   %a3@(16)
    beqs   Sfc_none
Sfc_cut:
    addql  #4,%sp
    moveq  #-1,%d0
    braw   Sfc_end
");
/* ---- which blocks can be in the picture ---- copies those numbers of a list */
__asm__("
    .text
    .even
    .globl StreetNear
StreetNear:
    moveml %d3-%d6/%a2-%a3,%sp@-
    moveal %sp@(28),%a0
    moveal %sp@(32),%a1
    moveal %sp@(36),%a2
    moveal %sp@(40),%a3
    movew  %a2@,%d5
    movew  %a2@(2),%d6
Snr_loop:
    moveq  #0,%d0
    moveb  %a0@+,%d0
    cmpib  #-1,%d0
    beqs   Snr_end
    movew  %d0,%d3
    lslw   #2,%d0
    movew  %a3@(2,%d0:w),%d2
    movew  %a3@(0,%d0:w),%d1
    addw   %d1,%d1
    addw   %d2,%d2
    movew  %d6,%d4
    addw   %a2@(30,%d1:w),%d4
    addw   %a2@(12,%d2:w),%d4
    movew  %d4,%d0
    addiw  #1664,%d0
    cmpiw  #8064,%d0
    bhis   Snr_loop
    movew  %d5,%d0
    addw   %a2@(12,%d1:w),%d0
    subw   %a2@(30,%d2:w),%d0
    bpls   Snr_a
    negw   %d0
Snr_a:
    subiw  #2272,%d0
    muls   #164,%d4
    asrl   #8,%d4
    cmpw   %d4,%d0
    bgts   Snr_loop
    moveb  %d3,%a1@+
    bras   Snr_loop
Snr_end:
    moveb  %d0,%a1@
    moveml %sp@+,%d3-%d6/%a2-%a3
    rts
");
/* ---- all windows of a wall ---- a1 = the Panes, a3 = inverse, a6 = the Trap. Three ways: a wall that
 * faces the camera and lies inside the screen (Tpn), columns cut into upright slices (Tpc), and
 * real quadrangles on steep walls (Swn_quads). */
__asm__("
    .text
    .even
    .globl StreetWindows
StreetWindows:
    moveal %sp@(4),%a0
    movew  %a0@(26),%d1
    subw   %a0@(8),%d1
    cmpiw  #5,%d1
    bges   Swn_go
    rts
Swn_go:
    moveml %d3-%d7/%a2-%a4/%a6,%sp@-
    moveal %a0,%a2
    moveal %sp@(46),%a4
    lea    streetPane@END.w(%a5),%a1
    lea    streetInverse@END.w(%a5),%a3
    lea    streetTrap@END.w(%a5),%a6
    moveq  #0,%d0
    moveb  %a4@(2),%d0
    movew  %d0,%a1@(24)
    movew  %sp@(50),%d2
    mulu   #13,%d0
    cmpw   %d0,%d1
    bges   Swn_a
    moveq  #99,%d2
Swn_a:
    movew  %d2,%a1@(28)
    movew  %sp@(44),%a1@(30)
    movew  %a4@,%d0
    movew  streetCs@END.w(%a5),%d3
    muls   %d0,%d3
    asrl   #8,%d3
    movew  streetSn@END.w(%a5),%d4
    muls   %d0,%d4
    asrl   #8,%d4
    moveb  %a2@(44),%d5
    btst   #1,%d5
    beqs   Swn_b
    exg    %d3,%d4
    negw   %d4
Swn_b:
    btst   #0,%d5
    beqs   Swn_c
    negw   %d3
    negw   %d4
Swn_c:
    moveq  #0,%d0
    moveb  %a4@(5),%d0
    movew  %d3,%d1
    muls   %d0,%d1
    movew  %d1,%a1@(8)
    muls   %d4,%d0
    movew  %d0,%a1@(10)
    movew  %d3,%d2
    lslw   #3,%d2
    subw   %d1,%d2
    movew  %d2,%a1@(12)
    movew  %d4,%d2
    lslw   #3,%d2
    subw   %d0,%d2
    movew  %d2,%a1@(14)
    moveq  #0,%d0
    moveb  %a4@(4),%d0
    movel  %a2@(36),%d6
    muls   %d0,%d3
    extl   %d3
    addl   %d3,%d6
    movel  %a2@(40),%d7
    muls   %d0,%d4
    extl   %d4
    addl   %d4,%d7
    movel  %d6,%a1@
    movel  %d7,%a1@(4)
    moveq  #0,%d3
    moveb  %a4@(6),%d3
    addw   %sp@(44),%d3
    negw   %d3
    lslw   #3,%d3
    addw   streetUp@END.w(%a5),%d3
    moveq  #0,%d0
    moveb  %a4@(7),%d0
    lslw   #3,%d0
    movew  %d0,%a1@(18)
    moveq  #0,%d2
    moveb  %a4@(8),%d2
    lslw   #3,%d2
    movew  %d2,%a1@(20)
    moveq  #0,%d1
    moveb  %a4@(3),%d1
    movew  %d1,%a1@(22)
    subqw  #1,%d1
    muls   %d1,%d2
    movew  %d3,%d5
    subw   %d0,%d5
    subw   %d2,%d5
    movew  %d5,%a1@(16)
    movew  %a2@(16),%d4
    movew  %a2@(34),%d0
    cmpw   %d0,%d4
    bges   Swn_d
    exg    %d0,%d4
Swn_d:
    subw   %d4,%d0
    negw   %d0
    movew  #136,%d1
    cmpiw  #-136,%d5
    bges   Swn_e
    movew  %d5,%d1
    negw   %d1
Swn_e:
    muls   %d1,%d0
    addl   %d0,%d0
    swap   %d0
    cmpiw  #3,%d0
    bccs   Swn_f
    moveq  #1,%d1
    bras   Swn_g
Swn_f:
    moveq  #0,%d2
    moveb  %a4@(5),%d2
    mulu   %d0,%d2
    moveq  #0,%d1
    movew  %d2,%d1
    movew  %a1@(24),%d2
    lslw   #3,%d2
    divu   %d2,%d1
    addqw  #1,%d1
Swn_g:
    movew  %d1,%a1@(26)
    moveq  #0,%d0
    btst   #0,%a2@(44)
    beqs   Swn_h
    moveb  %a4@(10),%d0
    bras   Swn_i
Swn_h:
    moveb  %a4@(9),%d0
Swn_i:
    cmpw   lastColor@END.w(%a5),%d0
    beqs   Swn_j
    movew  %d0,%sp@-
    jbsr   NewColor
    addql  #2,%sp
    lea    streetPane@END.w(%a5),%a1
Swn_j:
    cmpiw  #1,%a1@(26)
    bnew   Swn_loop
    tstb   %a2@(45)
    bnew   Swn_loop
    cmpiw  #99,%a1@(28)
    bnew   Swn_loop
    muls   %d4,%d5
    addl   %d5,%d5
    swap   %d5
    cmpiw  #-61,%d5
    bltw   Swn_loop
    muls   %d4,%d3
    addl   %d3,%d3
    swap   %d3
    cmpiw  #92,%d3
    bgew   Swn_loop
    lea    0x1F040204,%a0
Tpn_col:
    movel  %a1@,%d6
    movel  %a1@(4),%d7
    movel  %d7,%d0
    lsrl   #6,%d0
    andiw  #0xFFFE,%d0
    movew  %a3@(0,%d0:w),%d1
    movel  %d6,%d2
    asrl   #5,%d2
    muls   %d1,%d2
    addl   %d2,%d2
    swap   %d2
    addiw  #80,%d2
    movew  %a1@(8),%d0
    extl   %d0
    addl   %d0,%d6
    movew  %a1@(10),%d0
    extl   %d0
    addl   %d0,%d7
    movel  %d7,%d0
    lsrl   #6,%d0
    andiw  #0xFFFE,%d0
    movew  %a3@(0,%d0:w),%d3
    movel  %d6,%d5
    asrl   #5,%d5
    muls   %d3,%d5
    addl   %d5,%d5
    swap   %d5
    addiw  #80,%d5
    addw   %d3,%d1
    lsrw   #1,%d1
    movew  %a1@(12),%d0
    extl   %d0
    addl   %d0,%d6
    movel  %d6,%a1@
    movew  %a1@(14),%d0
    extl   %d0
    addl   %d0,%d7
    movel  %d7,%a1@(4)
    tstw   %d5
    bles   Tpn_skip
    cmpiw  #160,%d2
    bges   Tpn_skip
    cmpw   %d2,%d5
    bgts   Tpn_a
    movew  %d2,%d5
    addqw  #1,%d5
Tpn_a:
    tstw   %d2
    bpls   Tpn_b
    clrw   %d2
Tpn_b:
    cmpiw  #160,%d5
    bles   Tpn_c
    movew  #160,%d5
Tpn_c:
    subw   %d2,%d5
    lslw   #8,%d5
    swap   %d5
    lslw   #8,%d2
    swap   %d2
    movew  %a1@(16),%d0
    muls   %d1,%d0
    addl   %d0,%d0
    lsll   #8,%d0
    addl   streetRow24@END.w(%a5),%d0
    movew  %a1@(18),%d3
    muls   %d1,%d3
    addl   %d3,%d3
    lsll   #8,%d3
    movew  %a1@(20),%d4
    muls   %d1,%d4
    addl   %d4,%d4
    lsll   #8,%d4
    movew  %a1@(22),%d1
    subqw  #1,%d1
Tpn_row:
    movel  %d0,%d6
    swap   %d6
    clrb   %d6
    movel  %d0,%d7
    addl   %d3,%d7
    swap   %d7
    clrb   %d7
    addl   %d4,%d0
    subw   %d6,%d7
    beqs   Tpn_one
Tpn_ok:
    subqw  #2,%a6@(24)
    bmis   Tpn_wait
Tpn_send:
    movew  %d7,%d5
    movel  %d5,%a0@
    movew  %d6,%d2
    movel  %d2,%a0@(4)
    dbra   %d1,Tpn_row
Tpn_skip:
    subqw  #1,%a1@(24)
    bnew   Tpn_col
Swn_end:
    moveml %sp@+,%d3-%d7/%a2-%a4/%a6
    rts
Tpn_one:
    movew  #256,%d7
    bras   Tpn_ok
Tpn_wait:
    jbsr   Trap_room
    bras   Tpn_send

| d6 d7 = x0 x1 on the screen, d3 d4 = scales there
Swn_loop:
    movel  %a1@,%d6
    movel  %a1@(4),%d2
    moveal %d6,%a0
    addaw  %a1@(8),%a0
    moveal %d2,%a2
    addaw  %a1@(10),%a2
    movel  %a0,%d7
    movew  %a1@(12),%d0
    extl   %d0
    addl   %d7,%d0
    movel  %d0,%a1@
    movew  %a1@(14),%d0
    extl   %d0
    addl   %a2,%d0
    movel  %d0,%a1@(4)
    movew  #4096,%d1
    extl   %d1
    cmpl   %d1,%d2
    bltw   Swn_next
    cmpal  %d1,%a2
    bltw   Swn_next
    lsrl   #6,%d2
    andiw  #0xFFFE,%d2
    movew  %a3@(0,%d2:w),%d3
    asrl   #5,%d6
    muls   %d3,%d6
    addl   %d6,%d6
    swap   %d6
    addiw  #80,%d6
    cmpiw  #160,%d6
    bgew   Swn_next
    movel  %a2,%d2
    lsrl   #6,%d2
    andiw  #0xFFFE,%d2
    movew  %a3@(0,%d2:w),%d4
    asrl   #5,%d7
    muls   %d4,%d7
    addl   %d7,%d7
    swap   %d7
    addiw  #80,%d7
    blew   Swn_next
    cmpw   %d6,%d7
    bgts   Swn_k
    movew  %d6,%d7
    addqw  #1,%d7
Swn_k:
    cmpiw  #99,%a1@(28)
    beqs   Swn_l
    movew  %d6,%a1@(32)
    movew  %d7,%a1@(34)
    movew  %d3,%a1@(36)
    movew  %d4,%a1@(38)
Swn_l:
    movew  %a1@(26),%d2
    cmpiw  #4,%d2
    bhiw   Swn_quads
    subqw  #1,%d2
    bnes   Swn_slices
    movew  %d3,%d1
    addw   %d4,%d1
    lsrw   #1,%d1
    movew  %d6,%d2
    movew  %d7,%d5
    bsrw   Tpc_column
    braw   Swn_bar
Swn_slices:
    movew  %d2,%a1@(48)
    addqw  #1,%d2
    movew  %d6,%a1@(44)
    movew  %d7,%a1@(46)
    subw   %d6,%d7
    extl   %d7
    lsll   #6,%d7
    divs   %d2,%d7
    movew  %d7,%a1@(40)
    subw   %d3,%d4
    extl   %d4
    divs   %d2,%d4
    movew  %d4,%a1@(42)
    asrw   #1,%d4
    addw   %d4,%d3
    moveaw %d3,%a4
    extl   %d6
    lsll   #6,%d6
    moveal %d6,%a2
Swn_slice:
    addaw  %a1@(40),%a2
    movel  %a2,%d5
    asrl   #6,%d5
    movew  %a1@(44),%d2
    movew  %d5,%a1@(44)
    cmpw   %d2,%d5
    bles   Swn_m
    movew  %a4,%d1
    bsrw   Tpc_column
Swn_m:
    addaw  %a1@(42),%a4
    subqw  #1,%a1@(48)
    bnes   Swn_slice
    movew  %a1@(46),%d5
    movew  %a1@(44),%d2
    cmpw   %d2,%d5
    bles   Swn_bar
    movew  %a4,%d1
    bsrw   Tpc_column
Swn_bar:
    cmpiw  #99,%a1@(28)
    beqs   Swn_next
    movew  %a1@(34),%d0
    subw   %a1@(32),%d0
    cmpiw  #6,%d0
    bles   Swn_next
    jbsr   StreetBar
    lea    streetPane@END.w(%a5),%a1
Swn_next:
    subqw  #1,%a1@(24)
    bnew   Swn_loop
    braw   Swn_end

| d3 d4 = the upper edge left and right, 16.16, d5 d6 = storey, a2 a4 = window
Swn_quads:
    lea    quad@END.w(%a5),%a0
    moveb  #4,%a0@(1)
    movew  %d6,%a0@(2)
    movew  %d6,%a0@(14)
    movew  %d7,%a0@(6)
    movew  %d7,%a0@(10)
    movel  %a0,%sp@-
    movel  %a6,%sp@-
    movew  %a1@(20),%d5
    movew  %d5,%d6
    muls   %d3,%d5
    addl   %d5,%d5
    muls   %d4,%d6
    addl   %d6,%d6
    movew  %a1@(18),%d0
    movew  %d0,%d1
    muls   %d3,%d0
    addl   %d0,%d0
    moveal %d0,%a2
    muls   %d4,%d1
    addl   %d1,%d1
    moveal %d1,%a4
    movew  %a1@(16),%d0
    muls   %d0,%d3
    addl   %d3,%d3
    muls   %d0,%d4
    addl   %d4,%d4
    moveq  #0,%d0
    movew  streetHorizon@END.w(%a5),%d0
    swap   %d0
    addl   %d0,%d3
    addl   %d0,%d4
    movew  %a1@(22),%d7
    subqw  #1,%d7
Swn_quad:
    movel  %d3,%d0
    addl   %a2,%d0
    swap   %d0
    movel  %d4,%d1
    addl   %a4,%d1
    swap   %d1
    tstw   %d0
    bgts   Swn_n
    tstw   %d1
    bles   Swn_o
Swn_n:
    moveal %sp@(4),%a0
    movew  %d0,%a0@(4)
    movew  %d1,%a0@(8)
    movel  %d4,%d0
    swap   %d0
    movew  %d0,%a0@(12)
    movel  %d3,%d0
    swap   %d0
    movew  %d0,%a0@(16)
    jbsr   TrapPoly
Swn_o:
    addl   %d5,%d3
    addl   %d6,%d4
    dbra   %d7,Swn_quad
    addql  #8,%sp
    lea    streetPane@END.w(%a5),%a1
    braw   Swn_bar

| One rectangle a storey, from d2 to d5 on the screen, d1 = scale. Keeps a1 to a6.
Tpc_column:
    tstw   %d2
    bpls   Tpc_a
    clrw   %d2
Tpc_a:
    cmpiw  #160,%d5
    bles   Tpc_b
    movew  #160,%d5
Tpc_b:
    subw   %d2,%d5
    bles   Tpc_end
    lslw   #8,%d5
    swap   %d5
    lslw   #8,%d2
    swap   %d2
    lea    0x1F040204,%a0
    movew  %a1@(16),%d0
    muls   %d1,%d0
    addl   %d0,%d0
    moveq  #0,%d7
    movew  streetHorizon@END.w(%a5),%d7
    swap   %d7
    addl   %d7,%d0
    movew  %a1@(18),%d3
    muls   %d1,%d3
    addl   %d3,%d3
    movew  %a1@(20),%d4
    muls   %d1,%d4
    addl   %d4,%d4
    movew  %a1@(22),%d1
    subqw  #1,%d1
Tpc_row:
    movel  %d0,%d6
    swap   %d6
    movel  %d0,%d7
    addl   %d4,%d0
    addl   %d3,%d7
    swap   %d7
    tstw   %d7
    bmis   Tpc_next
    cmpiw  #160,%d6
    bges   Tpc_end
    tstw   %d6
    bpls   Tpc_c
    clrw   %d6
Tpc_c:
    cmpiw  #160,%d7
    bles   Tpc_d
    movew  #160,%d7
Tpc_d:
    subw   %d6,%d7
    beqs   Tpc_one
Tpc_ok:
    subqw  #2,%a6@(24)
    bmis   Tpc_wait
Tpc_send:
    lslw   #8,%d7
    movew  %d7,%d5
    movel  %d5,%a0@
    lslw   #8,%d6
    movew  %d6,%d2
    movel  %d2,%a0@(4)
Tpc_next:
    dbra   %d1,Tpc_row
Tpc_end:
    rts
Tpc_one:
    moveq  #1,%d7
    bras   Tpc_ok
Tpc_wait:
    jbsr   Trap_room
    bras   Tpc_send
");
#endif

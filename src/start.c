/* The start code of the compiler calls PilotMain with a short call; everything else is in the second part.
 * Palm OS also calls every program after a HotSync, a reset, a change of the clock and for Find. Then there are
 * no globals, and the address of the second part is a global: such calls must end here, before AppMain. */
#include <PalmOS.h>
#include "front.h"
UInt32 AppMain(UInt16 cmd, MemPtr cmdPBP, UInt16 launchFlags) FRONT;
UInt32 PilotMain(UInt16 cmd, MemPtr cmdPBP, UInt16 launchFlags);
UInt32 PilotMain(UInt16 cmd, MemPtr cmdPBP, UInt16 launchFlags) {
    if(cmd!=sysAppLaunchCmdNormalLaunch||!(launchFlags&sysAppLaunchFlagNewGlobals)) return 0;
    return AppMain(cmd,cmdPBP,launchFlags);
}

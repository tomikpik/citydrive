/* As much of Palm OS as src/main.c needs, for tests/test_drive_main.c. */
#ifndef TEST_PALMOS_H
#define TEST_PALMOS_H
#include <stdint.h>
#include <stddef.h>
typedef uint8_t UInt8; typedef uint16_t UInt16; typedef uint32_t UInt32; typedef int16_t Int16; typedef int32_t Int32; typedef int16_t Coord;
typedef char Char; typedef unsigned char Boolean; typedef void *MemPtr; typedef void *MemHandle; typedef UInt16 DmResID;
#define true 1
#define false 0
#define errNone 0
#define dmErrResourceNotFound 0x207
#define sysAppLaunchCmdNormalLaunch 0
#define evtWaitForever (-1)
enum { nilEvent, penDownEvent, penUpEvent, penMoveEvent, keyDownEvent, winEnterEvent, winExitEvent, ctlSelectEvent, frmLoadEvent, frmOpenEvent, frmUpdateEvent, appStopEvent };
enum { vchrPageUp=11, vchrPageDown=12, vchrMenu=0x105, vchrFind=0x10A, vchrHard1=0x204, vchrHard2, vchrHard3, vchrHard4 };
typedef struct { int eType; Coord screenX,screenY; struct { struct { UInt16 chr,keyCode,modifiers; } keyDown; struct { UInt16 controlID; } ctlSelect; } data; } EventType;
#define keyBitPowerButton 1
#define keyBitPageUp 2
#define keyBitPageDown 4
#define keyBitHard1 8
#define keyBitHard2 16
#define keyBitHard3 32
#define keyBitHard4 64
#define keyBitsAll 0xFFFFFFFFUL
typedef struct { int w; UInt8 *bits; } BitmapType; typedef BitmapType *WinHandle;
typedef struct { Coord x,y,w,h; } RectangleType; typedef struct { UInt8 index,r,g,b; } RGBColorType; typedef struct { int id; } FormType;
typedef Boolean FormEventHandlerType(EventType *);
enum { stdFont, boldFont }; enum { prefGameSoundVolume=3 }; enum { sndCmdFrqOn=1, sndCmdQuiet }; 
#define sndMaxAmp 64
typedef struct { int cmd; UInt32 param1; UInt16 param2,param3; } SndCommandType;
UInt32 TimGetTicks(void); UInt16 SysTicksPerSecond(void); void EvtGetEvent(EventType *,Int32); void EvtResetAutoOffTimer(void); void EvtFlushKeyQueue(void); void EvtFlushPenQueue(void);
UInt32 KeyCurrentState(void); UInt32 KeySetMask(UInt32); Boolean SysHandleEvent(EventType *); Boolean MenuHandleEvent(void *,EventType *,UInt16 *);
MemHandle DmGetResource(UInt32,DmResID); void DmReleaseResource(MemHandle); void *MemHandleLock(MemHandle); void MemHandleUnlock(MemHandle); void *MemPtrNew(UInt32); void MemPtrFree(void *);
Int16 PrefGetAppPreferences(UInt32,UInt16,void *,UInt16 *,Boolean); void PrefSetAppPreferences(UInt32,UInt16,Int16,const void *,UInt16,Boolean); UInt32 PrefGetPreference(int);
BitmapType *BmpCreate(Coord,Coord,UInt8,void *,UInt16 *); void BmpDelete(BitmapType *); void BmpGetDimensions(BitmapType *,Coord *,Coord *,UInt16 *); void *BmpGetBits(BitmapType *);
WinHandle WinCreateBitmapWindow(BitmapType *,UInt16 *); void WinDeleteWindow(WinHandle,Boolean); WinHandle WinSetDrawWindow(WinHandle); WinHandle WinGetDisplayWindow(void);
void RctSetRectangle(RectangleType *,Coord,Coord,Coord,Coord); void WinEraseRectangle(RectangleType *,UInt16); void WinDrawChars(const Char *,Int16,Coord,Coord); UInt8 WinRGBToIndex(const RGBColorType *);
UInt16 FntCharsWidth(const Char *,Int16); UInt8 FntSetFont(UInt8); UInt16 SndDoCmd(void *,SndCommandType *,Boolean);
Int16 StrPrintF(Char *,const Char *,...); Char *StrCopy(Char *,const Char *); UInt16 StrLen(const Char *);
FormType *FrmInitForm(UInt16); void FrmSetActiveForm(FormType *); FormType *FrmGetActiveForm(void); void FrmSetEventHandler(FormType *,FormEventHandlerType *); void FrmDrawForm(FormType *);
UInt16 FrmGetObjectIndex(FormType *,UInt16); Int16 FrmGetControlValue(FormType *,UInt16); void FrmSetControlValue(FormType *,UInt16,Int16); Boolean FrmDispatchEvent(EventType *); void FrmCloseAllForms(void);
#endif

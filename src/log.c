#include "log.h"
#define LOG_NAME "CityDrive Log"
#define LOG_RECORDS 60
#define LOG_LIMIT 16000UL         /* bytes in one record */

static DmOpenRef Open(void)
{
    LocalID id=DmFindDatabase(0,LOG_NAME); UInt32 creator=0; UInt16 attr;
    if(!id) {
        if(DmCreateDatabase(0,LOG_NAME,'M1Cv','DATA',false) || !(id=DmFindDatabase(0,LOG_NAME))) return NULL;
        /* Backed up by an ordinary HotSync too. */
        if(!DmDatabaseInfo(0,id,NULL,&attr,NULL,NULL,NULL,NULL,NULL,NULL,NULL,NULL,NULL)) {
            attr|=dmHdrAttrBackup; DmSetDatabaseInfo(0,id,NULL,&attr,NULL,NULL,NULL,NULL,NULL,NULL,NULL,NULL,NULL);
        }
    }
    if(DmDatabaseInfo(0,id,NULL,NULL,NULL,NULL,NULL,NULL,NULL,NULL,NULL,NULL,&creator) || creator!='M1Cv') return NULL;
    return DmOpenDatabase(0,id,dmModeReadWrite);
}
static void Append(DmOpenRef db, const Char *line)
{
    UInt16 n=DmNumRecords(db),length=StrLen(line); MemHandle h; UInt32 size; Char *p;
    if(!n || !(h=DmQueryRecord(db,(UInt16)(n-1)))) return;
    size=MemHandleSize(h);                    /* ends with a zero byte */
    if(size+length+1>LOG_LIMIT || !DmResizeRecord(db,(UInt16)(n-1),size+length+1)) return;
    h=DmGetRecord(db,(UInt16)(n-1)); if(!h) return;
    p=MemHandleLock(h);
    DmWrite(p,size-1,line,length); DmWrite(p,size-1+length,"\n",2);
    MemHandleUnlock(h); DmReleaseRecord(db,(UInt16)(n-1),true);
}
void LogLine(const Char *line)
{
    DmOpenRef db=Open(); if(!db) return;
    Append(db,line); DmCloseDatabase(db);
}
void LogBegin(const Char *what)
{
    DmOpenRef db=Open(); UInt16 at=dmMaxRecordIndex; MemHandle h; DateTimeType t; Char b[80];
    if(!db) return;
    while(DmNumRecords(db)>=LOG_RECORDS) if(DmRemoveRecord(db,0)) break;
    h=DmNewRecord(db,&at,1);
    if(h) {
        DmSet(MemHandleLock(h),0,1,0); MemHandleUnlock(h); DmReleaseRecord(db,at,true);
        TimSecondsToDateTime(TimGetSeconds(),&t);
        StrPrintF(b,"%d-%02d-%02d %02d:%02d:%02d %s",t.year,t.month,t.day,t.hour,t.minute,t.second,what);
        Append(db,b);
    }
    DmCloseDatabase(db);
}
void LogData(const void *data, UInt32 size)
{
    DmOpenRef db=Open(); UInt16 at=dmMaxRecordIndex; MemHandle h;
    if(!db) return;
    h=DmNewRecord(db,&at,size);
    if(h) { DmWrite(MemHandleLock(h),0,data,size); MemHandleUnlock(h); DmReleaseRecord(db,at,true); }
    DmCloseDatabase(db);
}

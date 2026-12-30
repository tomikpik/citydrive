#ifndef CITYDRIVE_LOG_H
#define CITYDRIVE_LOG_H
#include "front.h"
#include <PalmOS.h>
/* Text log in the database "CityDemo Log", one record per run. Every line is
 * stored at once, so the last line survives a crash. */
void LogBegin(const Char *what) FRONT;
void LogLine(const Char *line) FRONT;
void LogData(const void *data, UInt32 size) FRONT;     /* a record of its own */
#endif

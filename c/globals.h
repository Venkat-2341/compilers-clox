#ifndef clox_globals_h
#define clox_globals_h

#include "object.h"
#include "table.h"
#include "value.h"

typedef struct {
  Value globalsValue[UINT8_COUNT];
  bool globalsDefined[UINT8_COUNT];
  int globalsCount;
  Table globalsIndex; // ObjString* -> index(Value)
  ObjString* globalsName[UINT8_COUNT];
} Globals;

uint8_t allocateGlobalSlot(ObjString* variableString, Globals* globals);
void markGlobals(Globals* globals);

#endif
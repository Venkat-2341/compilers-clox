#include "globals.h"
#include "memory.h"

uint8_t allocateGlobalSlot(ObjString* variableString, Globals* globals) {
  Value globalIndexValue;
  if (tableGet(&globals->globalsIndex, variableString, &globalIndexValue)) {
    return (uint8_t)AS_NUMBER(globalIndexValue);
  }

  uint8_t idx = globals->globalsCount++;
  tableSet(&globals->globalsIndex, variableString, NUMBER_VAL(idx));
  globals->globalsName[idx] = variableString;
  return idx;
}

bool setGlobalValue(ObjString* variableString, Globals* globals, Value value) {
    Value globalIndexValue;
    if (tableGet(&globals->globalsIndex, variableString, &globalIndexValue)) {
        globals->globalsValue[(uint8_t)AS_NUMBER(globalIndexValue)] = value;
        return true;
    }
    return false;
}


void markGlobals(Globals* globals) {
  for (int i = 0; i < globals->globalsCount; i++) {
    markObject((Obj*)globals->globalsName[i]);
    markValue(globals->globalsValue[i]);
  }
}
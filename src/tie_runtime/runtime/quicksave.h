#ifndef TIE_RUNTIME_QUICKSAVE_H
#define TIE_RUNTIME_QUICKSAVE_H
#include <stdbool.h>

void TieQuicksave_Request(bool load);
/* Called once at the host tick boundary, before the task stack advances. */
bool TieQuicksave_Service(void);
void TieQuicksave_SetMissionScene(int scene);
bool TieQuicksave_ResumePending(void);
void TieQuicksave_PrepareMission(void);
bool TieQuicksave_RestorePending(void);
void TieQuicksave_Shutdown(void);
/* UI consumes one-shot status; errors can also be shown outside flight. */
const char* TieQuicksave_ConsumeStatus(void);
#endif

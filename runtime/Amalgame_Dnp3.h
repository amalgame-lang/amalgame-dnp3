/* Amalgame_Dnp3.h — runtime header for the amalgame-dnp3 package.
 * Forward declarations only : the implementation lives in the @c block
 * of facade.am, compiled into libamalgame-pkg-Dnp3.a.
 *
 *   import Amalgame.Dnp3
 *
 * Return codes : >= 0 ok, -1 no response, -2 refused by the outstation,
 * -4 bad argument. Dnp3.LastError(h) gives the text. */

#ifndef AMALGAME_DNP3_H
#define AMALGAME_DNP3_H

#include "_runtime.h"
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

int64_t     Amalgame_Dnp3_Dnp3_Connect(code_string host, int64_t port, int64_t station, int64_t master, int64_t timeoutMs);
void        Amalgame_Dnp3_Dnp3_Close(int64_t h);
void        Amalgame_Dnp3_Dnp3_SetPolling(int64_t h, int64_t eventMs, int64_t integrityMs, code_bool unsolicited);
code_bool   Amalgame_Dnp3_Dnp3_IsUp(int64_t h);
code_string Amalgame_Dnp3_Dnp3_LastError(int64_t h);
int64_t     Amalgame_Dnp3_Dnp3_Integrity(int64_t h, int64_t timeoutMs);
int64_t     Amalgame_Dnp3_Dnp3_Iin(int64_t h);
double      Amalgame_Dnp3_Dnp3_Value(int64_t h, int64_t type, int64_t index);
int64_t     Amalgame_Dnp3_Dnp3_Flags(int64_t h, int64_t type, int64_t index);
int64_t     Amalgame_Dnp3_Dnp3_Age(int64_t h, int64_t type, int64_t index);
int64_t     Amalgame_Dnp3_Dnp3_Time(int64_t h, int64_t type, int64_t index);
code_string Amalgame_Dnp3_Dnp3_Points(int64_t h);
int64_t     Amalgame_Dnp3_Dnp3_Command(int64_t h, int64_t index, int64_t kind, double value, code_bool sbo);
int64_t     Amalgame_Dnp3_Dnp3_CommandStatus(int64_t h);

code_bool   Amalgame_Dnp3_Dnp3_ServerStart(code_string host, int64_t port, int64_t address);
code_string Amalgame_Dnp3_Dnp3_ServerLastError(void);
void        Amalgame_Dnp3_Dnp3_ServerSet(int64_t type, int64_t index, double value, int64_t flags);
void        Amalgame_Dnp3_Dnp3_ServerAddCommand(int64_t kind, int64_t index);
void        Amalgame_Dnp3_Dnp3_ServerRefuse(int64_t kind, int64_t index, int64_t status);
double      Amalgame_Dnp3_Dnp3_ServerGet(int64_t kind, int64_t index);
int64_t     Amalgame_Dnp3_Dnp3_ServerCommandCount(void);
int64_t     Amalgame_Dnp3_Dnp3_ServerPendingEvents(void);
code_bool   Amalgame_Dnp3_Dnp3_ServerRestartPending(void);
code_bool   Amalgame_Dnp3_Dnp3_ServerTimeSet(void);

#ifdef __cplusplus
}
#endif

#endif /* AMALGAME_DNP3_H */

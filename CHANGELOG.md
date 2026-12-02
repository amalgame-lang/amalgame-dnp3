# Changelog

## v0.1.0 — 2026-12-02

First version.

- Master : `Connect`, `SetPolling`, `IsUp`, `Integrity`, `Iin`, `Value`, `Flags`, `Age`, `Time`, `Points`, `Command`, `CommandStatus`, `LastError`, `Close`. The link is kept by a thread : integrity poll on each (re)connection, restart bit cleared, clock set (LAN procedure or g50v1), unsolicited reporting enabled, event and integrity polls, multi-fragment responses, confirmations, link status answered, reconnection. Every static, event and packed variation of groups 1, 3, 10, 20, 21, 30, 40 ; relative time after a CTO. Controls : CROB (latch, pulse, trip / close) and analog outputs (int32, int16, float, double), direct operate or select-before-operate, the outstation's status in words.
- Outstation simulator : `ServerStart`, `ServerSet` (events by class), `ServerAddCommand`, `ServerRefuse`, `ServerGet` (NaN until commanded), `ServerCommandCount`, `ServerPendingEvents`, `ServerRestartPending`, `ServerTimeSet` ; class reads, events kept until confirmed, unsolicited responses, select / operate, time synchronization.
- Tests :
  - `tests/dnp3_smoke.am` 36/36 (Linux, Windows 11) ;
  - `tests/interop.sh` 67/67 against opendnp3, both ways.

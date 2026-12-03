# amalgame-dnp3

DNP3 (IEEE 1815) for [Amalgame](https://github.com/amalgame-lang/Amalgame) : telecontrol over TCP, port 20000.

- **Master** : the SCADA. It keeps a link to an outstation (an RTU, the remote unit of a pumping station, a substation, a recloser). It holds the latest value of every point the outstation reports, with its flags and time, and sends controls.
- **Outstation** : a simulator, for tests and demos.

It runs on Linux, macOS / BSD and Windows (MinGW-w64). Pure C over BSD sockets / Winsock, with no opendnp3.

```
[dependencies.dnp3]
git = "github.com/amalgame-lang/amalgame-dnp3"
tag = "v0.1.0"
```

## Master

```
import Amalgame.Dnp3

let h: int = Dnp3.Connect("192.168.1.50", 20000, 10, 1, 2000)  // outstation 10, master 1, timeout ms
Dnp3.Integrity(h, 5000)                                      // class 1, 2, 3 then 0, waited for
let f: float = Dnp3.Value(h, 30, 3)                          // analog input 3
if (Dnp3.Flags(h, 30, 3) != 1) { ... }                       // not ONLINE, restart, comm lost, over-range...
let t: int = Dnp3.Time(h, 30, 3)                             // the outstation's time of the event (Unix ms, UTC)
Dnp3.Command(h, 0, 43, 240.0, true)                          // analog output, float, select-before-operate
```

**The link** is kept by a thread. On each connection and reconnection :
- an integrity poll (class 1, 2, 3, then 0) ;
- the restart bit (IIN1.7) is cleared, then a new integrity poll ;
- the clock is set when the outstation asks (IIN1.4) : the LAN procedure (record current time, then g50v3), or g50v1 when the outstation does not know it ;
- unsolicited reporting is enabled.

Then :
- an event poll (class 1, 2, 3) every second ;
- an integrity poll every hour, and at once after an event buffer overflow (IIN2.3) ;
- the unsolicited responses are taken and confirmed at any time, also while a request waits for its response ;
- the link status requests of the outstation are answered.

Responses of more than one fragment are read, and every fragment is confirmed when the outstation asks. Three requests without a response drop the link and reopen it. `SetPolling(h, eventMs, integrityMs, unsolicited)` changes the periods.

While the link is down, every point carries COMM_LOST (0x04).

**Point types**, by their static group :

| Type | Points | Read |
|---|---|---|
| 1 | binary inputs | g1v1 (packed), g1v2 ; events g2v1, g2v2, g2v3 |
| 3 | double-bit inputs (0 intermediate, 1 off, 2 on, 3 indeterminate) | g3v1 (packed), g3v2 ; events g4v1-3 |
| 10 | binary output status | g10v1 (packed), g10v2 ; events g11v1-2 |
| 20 | counters | g20v1, 2, 5, 6 ; events g22v1, 2, 5, 6 |
| 21 | frozen counters | g21v1, 2, 5, 6, 9, 10 ; events g23v1, 2, 5, 6 |
| 30 | analog inputs | g30v1-6 ; events g32v1-8 |
| 40 | analog output status | g40v1-4 ; events g42v1-8 |

Event times are absolute (48 bits) or relative to a common time of occurrence (g51).

**Flags** : -1 never received ; otherwise :
- 0x01 ONLINE (1 alone : a good value ; variations without flags read 1) ;
- 0x02 RESTART ;
- 0x04 COMM_LOST ;
- 0x08 REMOTE_FORCED, 0x10 LOCAL_FORCED ;
- 0x20 over-range (analog), chatter filter (binary), rollover (counter) ;
- 0x40 reference error (analog), discontinuity (counter).

**Controls**, their response awaited, in direct operate or select-before-operate :

| Kind | Control |
|---|---|
| 1 | latch on / off (CROB) |
| 2 | pulse on / off (CROB) |
| 3 | close / trip (CROB) |
| 41 | analog output, int32 (g41v1) |
| 42 | analog output, int16 (g41v2) |
| 43 | analog output, float (g41v3) |
| 44 | analog output, double (g41v4) |

`Command` returns :
- 1 done ;
- -2 refused : `LastError` gives the outstation's status in words (« the point is in local control (status 7) », « control not supported for this point (status 4) »), `CommandStatus` its code ; a refused select sends no operate ;
- -1 no response in time, or link down ;
- -4 bad argument.

`Points(h)` lists every point received, as JSON. It is used to discover an outstation. `Iin(h)` gives the last internal indications.

## Outstation simulator

```
Dnp3.ServerStart("127.0.0.1", 20000, 10)          // address 10
Dnp3.ServerSet(30, 0, 72.5, 1)                    // analog input 0, ONLINE ; a change makes an event
Dnp3.ServerAddCommand(41, 0)                      // an analog output it accepts
Dnp3.ServerRefuse(41, 1, 7)                       // controls on 41/1 answered LOCAL
let sp: float = Dnp3.ServerGet(41, 0)             // what a master commanded (NaN : never)
```

The simulator answers :
- reads of class 0, 1, 2, 3 and of a whole type ;
- events with their time, kept until the master confirms them (class 1 binaries, 2 analogs, 3 counters), polled or unsolicited when the master enabled it ;
- the restart bit and the need of time, until the master clears them ;
- select, operate, direct operate (with and without acknowledgement) ; an operate without its select is refused (status 2) ;
- delay measurement, record current time, link services.

## Tests

- `tests/dnp3_smoke.am` : 38 checks, on Linux and Windows 11.
- `tests/interop.sh` : 67 checks against **opendnp3** (Apache 2.0), in both directions. opendnp3 is built from its sources by the test (`OPENDNP3`), used by the tests only, never distributed nor linked into the package.

## Licence

Apache 2.0.

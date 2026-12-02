// tests/interop/peer.cpp — opendnp3 (Apache 2.0, written independently of
// this package) as the other side of tests/interop.sh. Built by the test
// against an opendnp3 build ; never linked into the package.
//
//   peer outstation PORT   an opendnp3 outstation (address 10, master 1) :
//                          every static variation, events with absolute and
//                          relative time, controls accepted, refused (LOCAL)
//                          or not supported, a database large enough for a
//                          multi-fragment integrity response
//   peer master PORT       an opendnp3 master against the package's outstation
//                          simulator : integrity, events, controls ; prints
//                          [PASS] / [FAIL] lines

#include <opendnp3/ConsoleLogger.h>
#include <opendnp3/DNP3Manager.h>
#include <opendnp3/channel/PrintingChannelListener.h>
#include <opendnp3/logging/LogLevels.h>
#include <opendnp3/master/DefaultMasterApplication.h>
#include <opendnp3/master/ISOEHandler.h>
#include <opendnp3/outstation/DefaultOutstationApplication.h>
#include <opendnp3/outstation/ICommandHandler.h>
#include <opendnp3/outstation/UpdateBuilder.h>

#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <future>
#include <map>
#include <mutex>
#include <string>
#include <thread>

using namespace opendnp3;

static void check(bool ok, const std::string& what) {
    std::printf("%s %s\n", ok ? "[PASS]" : "[FAIL]", what.c_str());
    std::fflush(stdout);
}
static uint64_t now_ms() {
    return (uint64_t) std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::system_clock::now().time_since_epoch()).count();
}
static void sleep_ms(int ms) { std::this_thread::sleep_for(std::chrono::milliseconds(ms)); }

// ── Outstation ──────────────────────────────────────────────────

static std::shared_ptr<IOutstation> g_out;

class Handler : public ICommandHandler {
public:
    void Begin() override {}
    void End() override {}
    CommandStatus Select(const ControlRelayOutputBlock& c, uint16_t i) override { return i <= 1 ? CommandStatus::SUCCESS : CommandStatus::NOT_SUPPORTED; }
    CommandStatus Operate(const ControlRelayOutputBlock& c, uint16_t i, IUpdateHandler& h, OperateType t) override {
        if (i > 1) return CommandStatus::NOT_SUPPORTED;
        // Trip / close : the code says which (the operation is a pulse) ; else latch / pulse on or off.
        bool on = c.tcc == TripCloseCode::CLOSE
            || (c.tcc == TripCloseCode::NUL && (c.opType == OperationType::LATCH_ON || c.opType == OperationType::PULSE_ON));
        std::printf("crob %u %s %s\n", i, on ? "on" : "off", t == OperateType::DirectOperate ? "direct" : "sbo");
        std::fflush(stdout);
        h.Update(BinaryOutputStatus(on, Flags(0x01), DNPTime(now_ms())), i);
        if (i == 1) {
            // A change of the process : events of every kind.
            h.Update(Binary(on, Flags(0x01), DNPTime(now_ms())), 2);
            h.Update(Analog(on ? 77.25 : 88.5, Flags(0x01), DNPTime(now_ms())), 2);
            h.Update(Counter(on ? 5 : 6, Flags(0x01), DNPTime(now_ms())), 0);
            h.Update(DoubleBitBinary(on ? DoubleBit::DETERMINED_ON : DoubleBit::DETERMINED_OFF, Flags(0x01), DNPTime(now_ms())), 0);
        }
        return CommandStatus::SUCCESS;
    }
    CommandStatus ao(double v, uint16_t i, IUpdateHandler* h, const char* kind) {
        if (i == 1) return CommandStatus::LOCAL;
        if (i != 0) return CommandStatus::NOT_SUPPORTED;
        if (h) {
            std::printf("ao %u %s %.6f\n", i, kind, v); std::fflush(stdout);
            h->Update(AnalogOutputStatus(v, Flags(0x01), DNPTime(now_ms())), i);
        }
        return CommandStatus::SUCCESS;
    }
    CommandStatus Select(const AnalogOutputInt16& c, uint16_t i) override { return ao(c.value, i, nullptr, "int16"); }
    CommandStatus Operate(const AnalogOutputInt16& c, uint16_t i, IUpdateHandler& h, OperateType) override { return ao(c.value, i, &h, "int16"); }
    CommandStatus Select(const AnalogOutputInt32& c, uint16_t i) override { return ao(c.value, i, nullptr, "int32"); }
    CommandStatus Operate(const AnalogOutputInt32& c, uint16_t i, IUpdateHandler& h, OperateType) override { return ao(c.value, i, &h, "int32"); }
    CommandStatus Select(const AnalogOutputFloat32& c, uint16_t i) override { return ao(c.value, i, nullptr, "float"); }
    CommandStatus Operate(const AnalogOutputFloat32& c, uint16_t i, IUpdateHandler& h, OperateType) override { return ao(c.value, i, &h, "float"); }
    CommandStatus Select(const AnalogOutputDouble64& c, uint16_t i) override { return ao(c.value, i, nullptr, "double"); }
    CommandStatus Operate(const AnalogOutputDouble64& c, uint16_t i, IUpdateHandler& h, OperateType) override { return ao(c.value, i, &h, "double"); }
};

static int run_outstation(int port) {
    DNP3Manager manager(2, ConsoleLogger::Create());
    auto channel = manager.AddTCPServer("server", levels::NORMAL, ServerAcceptMode::CloseExisting, IPEndpoint("127.0.0.1", (uint16_t) port), PrintingChannelListener::Create());

    DatabaseConfig db;
    for (uint16_t i = 0; i < 3; i++) db.binary_input[i] = BinaryConfig();
    db.binary_input[0].evariation = EventBinaryVariation::Group2Var2;   // absolute time
    db.binary_input[1].evariation = EventBinaryVariation::Group2Var1;   // no time
    db.binary_input[2].evariation = EventBinaryVariation::Group2Var3;   // relative to a CTO
    db.double_binary[0] = DoubleBitBinaryConfig();
    db.binary_output_status[0] = BOStatusConfig();
    db.binary_output_status[1] = BOStatusConfig();
    db.counter[0] = CounterConfig();
    db.counter[0].evariation = EventCounterVariation::Group22Var5;
    db.counter[1] = CounterConfig();
    db.counter[1].svariation = StaticCounterVariation::Group20Var6;      // 16 bits, no flags
    db.frozen_counter[0] = FrozenCounterConfig();
    // Analog inputs : one per static variation, then many (a response of more than one fragment).
    const StaticAnalogVariation sv[] = {StaticAnalogVariation::Group30Var1, StaticAnalogVariation::Group30Var2, StaticAnalogVariation::Group30Var5,
                                        StaticAnalogVariation::Group30Var6, StaticAnalogVariation::Group30Var3, StaticAnalogVariation::Group30Var4};
    for (uint16_t i = 0; i < 600; i++) {
        db.analog_input[i] = AnalogConfig();
        db.analog_input[i].clazz = PointClass::Class2;
        db.analog_input[i].svariation = i < 6 ? sv[i] : StaticAnalogVariation::Group30Var1;
        db.analog_input[i].evariation = EventAnalogVariation::Group32Var7;
    }
    db.analog_output_status[0] = AOStatusConfig();
    db.analog_output_status[0].svariation = StaticAnalogOutputStatusVariation::Group40Var3;
    db.analog_output_status[0].evariation = EventAnalogOutputStatusVariation::Group42Var7;
    db.analog_output_status[0].clazz = PointClass::Class2;

    OutstationStackConfig config(db);
    config.outstation.eventBufferConfig = EventBufferConfig::AllTypes(200);
    config.outstation.params.allowUnsolicited = true;
    config.link.LocalAddr = 10;
    config.link.RemoteAddr = 1;
    config.link.KeepAliveTimeout = TimeDuration::Seconds(5);   // link status requests the master must answer
    g_out = channel->AddOutstation("outstation", std::make_shared<Handler>(), DefaultOutstationApplication::Create(), config);
    g_out->Enable();

    UpdateBuilder b;
    uint64_t t = now_ms();
    b.Update(Binary(true, Flags(0x01), DNPTime(t)), 0);
    b.Update(Binary(false, Flags(0x01), DNPTime(t)), 1);
    b.Update(Binary(false, Flags(0x01), DNPTime(t)), 2);
    b.Update(DoubleBitBinary(DoubleBit::DETERMINED_ON, Flags(0x01), DNPTime(t)), 0);
    b.Update(BinaryOutputStatus(true, Flags(0x01), DNPTime(t)), 0);
    b.Update(BinaryOutputStatus(false, Flags(0x01), DNPTime(t)), 1);
    b.Update(Counter(42, Flags(0x01), DNPTime(t)), 0);
    b.FreezeCounter(0, false);                                   // frozen counter 0 : 42
    b.Update(Counter(4000000000u, Flags(0x01), DNPTime(t)), 0);
    b.Update(Counter(65000, Flags(0x01), DNPTime(t)), 1);
    b.Update(Analog(-100000, Flags(0x01), DNPTime(t)), 0);
    b.Update(Analog(-1234, Flags(0x01), DNPTime(t)), 1);
    b.Update(Analog(3.5, Flags(0x01), DNPTime(t)), 2);
    b.Update(Analog(12345.678901, Flags(0x01), DNPTime(t)), 3);
    b.Update(Analog(70000, Flags(0x01), DNPTime(t)), 4);
    b.Update(Analog(-5, Flags(0x01), DNPTime(t)), 5);
    for (uint16_t i = 6; i < 600; i++) b.Update(Analog(i * 10, Flags(i == 7 ? 0x21 : 0x01), DNPTime(t)), i);   // 7 : over-range
    b.Update(AnalogOutputStatus(240.0, Flags(0x01), DNPTime(t)), 0);
    g_out->Apply(b.Build());
    std::printf("ready\n"); std::fflush(stdout);
    for (;;) sleep_ms(1000);
}

// ── Master ──────────────────────────────────────────────────────

struct Seen { double value = NAN; uint8_t flags = 0; uint64_t time = 0; bool event = false; int count = 0; };
static std::mutex g_mu;
static std::map<std::pair<int, int>, Seen> g_seen;

class Soe : public ISOEHandler {
public:
    void BeginFragment(const ResponseInfo&) override {}
    void EndFragment(const ResponseInfo&) override {}
    template<class T> void put(int type, const HeaderInfo& info, const ICollection<Indexed<T>>& values, std::function<double(const T&)> val) {
        std::lock_guard<std::mutex> l(g_mu);
        values.ForeachItem([&](const Indexed<T>& v) {
            Seen& s = g_seen[{type, v.index}];
            s.value = val(v.value); s.flags = v.value.flags.value; s.time = v.value.time.value; s.event = info.isEventVariation; s.count++;
        });
    }
    void Process(const HeaderInfo& i, const ICollection<Indexed<Binary>>& v) override { put<Binary>(1, i, v, [](const Binary& x) { return x.value ? 1.0 : 0.0; }); }
    void Process(const HeaderInfo& i, const ICollection<Indexed<DoubleBitBinary>>& v) override { put<DoubleBitBinary>(3, i, v, [](const DoubleBitBinary& x) { return (double) DoubleBitSpec::to_type(x.value); }); }
    void Process(const HeaderInfo& i, const ICollection<Indexed<Analog>>& v) override { put<Analog>(30, i, v, [](const Analog& x) { return x.value; }); }
    void Process(const HeaderInfo& i, const ICollection<Indexed<Counter>>& v) override { put<Counter>(20, i, v, [](const Counter& x) { return (double) x.value; }); }
    void Process(const HeaderInfo& i, const ICollection<Indexed<FrozenCounter>>& v) override { put<FrozenCounter>(21, i, v, [](const FrozenCounter& x) { return (double) x.value; }); }
    void Process(const HeaderInfo& i, const ICollection<Indexed<BinaryOutputStatus>>& v) override { put<BinaryOutputStatus>(10, i, v, [](const BinaryOutputStatus& x) { return x.value ? 1.0 : 0.0; }); }
    void Process(const HeaderInfo& i, const ICollection<Indexed<AnalogOutputStatus>>& v) override { put<AnalogOutputStatus>(40, i, v, [](const AnalogOutputStatus& x) { return x.value; }); }
    void Process(const HeaderInfo&, const ICollection<Indexed<OctetString>>&) override {}
    void Process(const HeaderInfo&, const ICollection<Indexed<TimeAndInterval>>&) override {}
    void Process(const HeaderInfo&, const ICollection<Indexed<BinaryCommandEvent>>&) override {}
    void Process(const HeaderInfo&, const ICollection<Indexed<AnalogCommandEvent>>&) override {}
    void Process(const HeaderInfo&, const ICollection<DNPTime>&) override {}
};

static Seen seen(int type, int index) { std::lock_guard<std::mutex> l(g_mu); return g_seen[{type, index}]; }
static bool wait_value(int type, int index, double v, int ms) {
    for (int t = 0; t < ms; t += 20) { if (std::fabs(seen(type, index).value - v) < 1e-6) return true; sleep_ms(20); }
    return std::fabs(seen(type, index).value - v) < 1e-6;
}

// The result of a control : "SUCCESS" or the status of its point.
static std::string control(std::shared_ptr<IMaster> m, bool sbo, std::function<void(ICommandProcessor&, bool, const CommandResultCallbackT&)> send) {
    std::promise<std::string> p;
    auto cb = [&p](const ICommandTaskResult& r) {
        std::string s = TaskCompletionSpec::to_human_string(r.summary);
        r.ForeachItem([&s](const CommandPointResult& x) { s = CommandStatusSpec::to_human_string(x.status); });
        p.set_value(s);
    };
    send(*m, sbo, cb);
    auto f = p.get_future();
    if (f.wait_for(std::chrono::seconds(10)) != std::future_status::ready) return "no callback";
    return f.get();
}

static int run_master(int port) {
    DNP3Manager manager(2, ConsoleLogger::Create());
    auto channel = manager.AddTCPClient("client", levels::NORMAL, ChannelRetry::Default(), {IPEndpoint("127.0.0.1", (uint16_t) port)}, "0.0.0.0", PrintingChannelListener::Create());
    MasterStackConfig config;
    config.master.responseTimeout = TimeDuration::Seconds(2);
    config.master.timeSyncMode = TimeSyncMode::LAN;
    config.master.disableUnsolOnStartup = true;
    config.master.unsolClassMask = ClassField::AllEventClasses();
    config.link.LocalAddr = 1;
    config.link.RemoteAddr = 10;
    auto soe = std::make_shared<Soe>();
    auto master = channel->AddMaster("master", soe, DefaultMasterApplication::Create(), config);
    auto events = master->AddClassScan(ClassField::AllEventClasses(), TimeDuration::Seconds(1), soe);
    master->Enable();

    check(wait_value(30, 0, 253.125, 5000), "opendnp3 master : integrity poll of the simulator (analog input 253.125)");
    check(seen(1, 0).value == 1 && seen(1, 1).value == 0 && (seen(1, 0).flags & 0x01), "binary inputs, ONLINE");
    check(seen(3, 0).value == (double) DoubleBitSpec::to_type(DoubleBit::DETERMINED_ON), "double-bit input DETERMINED_ON");
    check(seen(10, 0).value == 1, "binary output status");
    check(seen(20, 0).value == 123456 && seen(21, 0).value == 100, "counter and frozen counter");
    check(std::fabs(seen(30, 1).value + 12.5) < 1e-9 && std::fabs(seen(40, 0).value - 240) < 1e-9, "analog input -12.5, analog output status 240");
    check(seen(30, 2).flags == 0, "analog input offline : flags 0");

    // The simulator changes values when control 1 is latched on (see dn_tool).
    std::string r = control(master, false, [](ICommandProcessor& p, bool, const CommandResultCallbackT& cb) { p.DirectOperate(ControlRelayOutputBlock(OperationType::LATCH_ON), 1, cb); });
    check(r == "SUCCESS", "direct operate, latch on control 1 : " + r);
    check(wait_value(30, 0, 260.5, 4000), "event from the simulator : analog input 260.5");
    Seen e = seen(30, 0);
    check(e.event && e.time > now_ms() - 10000 && e.time <= now_ms() + 1000, "an event with its time (g32v7, synchronized)");
    check(wait_value(1, 0, 0, 2000) && seen(1, 0).event, "binary event (g2v2)");

    r = control(master, true, [](ICommandProcessor& p, bool, const CommandResultCallbackT& cb) { p.SelectAndOperate(AnalogOutputFloat32(245.5f), 0, cb); });
    check(r == "SUCCESS", "select-before-operate, analog output float 245.5 : " + r);
    r = control(master, false, [](ICommandProcessor& p, bool, const CommandResultCallbackT& cb) { p.DirectOperate(AnalogOutputInt16(100), 0, cb); });
    check(r == "SUCCESS", "direct operate, analog output int16 100 : " + r);
    r = control(master, true, [](ICommandProcessor& p, bool, const CommandResultCallbackT& cb) { p.SelectAndOperate(ControlRelayOutputBlock(OperationType::PULSE_ON, TripCloseCode::TRIP), 0, cb); });
    check(r == "SUCCESS", "select-before-operate, trip on control 0 : " + r);
    r = control(master, false, [](ICommandProcessor& p, bool, const CommandResultCallbackT& cb) { p.DirectOperate(AnalogOutputInt32(50), 1, cb); });
    check(r == "LOCAL", "control refused by the simulator : " + r);
    r = control(master, false, [](ICommandProcessor& p, bool, const CommandResultCallbackT& cb) { p.DirectOperate(ControlRelayOutputBlock(OperationType::LATCH_ON), 9, cb); });
    check(r == "NOT_SUPPORTED", "unknown control point : " + r);

    std::printf("done\n"); std::fflush(stdout);
    sleep_ms(1500);
    return 0;
}

int main(int argc, char** argv) {
    if (argc < 3) { std::fprintf(stderr, "peer outstation|master PORT\n"); return 2; }
    int port = std::atoi(argv[2]);
    if (std::strcmp(argv[1], "outstation") == 0) return run_outstation(port);
    return run_master(port);
}

"""Generate leap.dll with the Lua backend of FABGen."""

import lang.lua
import lib.lua.std


class LeapClass(lang.lua.LuaClassTypeConverter):
    # These are private, owned types. Check the metatable before FABGen reads
    # userdata, including when a method is called with an explicit receiver.
    def check_call(self, in_var):
        return f'luaL_testudata(L, {in_var}, "{self.bound_name}") != nullptr'

    def to_c_call(self, in_var, out_var_p):
        check = f'luaL_checkudata(L, {in_var}, "{self.bound_name}");\n'
        return check + super().to_c_call(in_var, out_var_p)


def bind(gen):
    gen.start("leap")
    gen.add_include("string", True)
    gen.add_include("chrono", True)
    gen.add_include("thread", True)
    gen.add_include("leap/tracker.h", False)
    lib.lua.std.bind_std(gen)
    gen.insert_binding_code('''
static_assert(LUA_VERSION_NUM == 504 && sizeof(lua_Integer) == 8,
              "Use Lua 5.4 with 64-bit integers");

static double now_ms() {
    using namespace std::chrono;
    return duration<double, std::milli>(steady_clock::now().time_since_epoch()).count();
}

static void sleep_ms(int64_t ms) {
    std::this_thread::sleep_for(std::chrono::milliseconds(ms));
}
''')
    gen.add_custom_init_code("    luaL_checkversion(L);\n")
    gen.bind_function("now_ms", "double", [])
    gen.bind_function("sleep_ms", "void", ["int64_t ms"], {
        "validate_arg_in": [lambda gen, var, ctx:
            f'if ({var} < 0 || {var} > 60000) return luaL_error(L, "expected 0..60000 ms");\n']
    })

    gen.bind_named_enum("leap::Digit", "THUMB INDEX MIDDLE RING PINKY".split())
    gen.bind_named_enum("leap::Segment", "METACARPAL PROXIMAL INTERMEDIATE DISTAL".split())
    gen.bind_named_enum("leap::State", [
        "STOPPED", "CONNECTING", "SERVICE_CONNECTED", "DEVICE_READY", "RECONNECTING", "ERROR_STATE"
    ])

    def record(name, fields=(), construct=False):
        # FABGen uses the bound name as a Lua registry key across ALL modules.
        # Use private type names even for FrameBuffer, a common renderer class.
        key = "Leap" + name
        conv = gen.begin_class("leap::" + name, converter_class=LeapClass, bound_name=key,
                               noncopyable=name == "Tracker")
        if construct:
            gen.insert_binding_code(
                f"static leap::{name} *make_{name}() {{ return new leap::{name}(); }}\n"
            )
            gen.bind_function("make_" + name, f"leap::{name} *", [], {"new_obj": True}, bound_name=name)
        gen.bind_members(conv, ["const " + field for field in fields])
        gen.add_custom_init_code(f'''
    luaL_newmetatable(L, "{key}");
    lua_pushliteral(L, "leap.{name}");
    lua_setfield(L, -2, "__metatable");
    lua_pop(L, 1);
''')
        return conv

    def checked(conv, name, result, args, error):
        gen.bind_method(conv, name, result, ["int64_t " + a for a in args], {"exception": error})

    xyz = ["float x", "float y", "float z"]
    gen.end_class(record("Vec3", xyz))
    gen.end_class(record("Quat", xyz + ["float w"]))
    matrix = record("Mat4")
    checked(matrix, "get", "float", ["row", "column"], "matrix indices must be 0..3")
    gen.end_class(matrix)

    bone = record("Bone", ["bool valid", "float length", "float width"])
    gen.bind_method(bone, "get_prev_joint", "leap::Vec3", [])
    gen.bind_method(bone, "get_next_joint", "leap::Vec3", [])
    gen.bind_method(bone, "get_orientation", "leap::Quat", [])
    gen.bind_method(bone, "get_pose", "leap::Mat4", [])
    gen.end_class(bone)

    hand = record("Hand", [
        "bool valid", "bool is_left", "uint32_t id", "int64_t visible_time_us", "float palm_width",
        "float pinch_strength", "float pinch_distance", "float grab_strength", "float grab_angle"
    ])
    for field in ["position", "velocity", "normal", "direction"]:
        gen.bind_method(hand, "get_palm_" + field, "leap::Vec3", [])
    gen.bind_method(hand, "get_palm_orientation", "leap::Quat", [])
    gen.bind_method(hand, "get_palm_pose", "leap::Mat4", [])
    gen.bind_method(hand, "get_arm", "leap::Bone", [])
    checked(hand, "get_bone", "leap::Bone", ["digit", "segment"], "expected digit 0..4 and bone 0..3")
    checked(hand, "is_extended", "bool", ["digit"], "expected digit 0..4")
    gen.end_class(hand)

    common = ["leap::State state", "uint32_t device_id", "int64_t epoch"]
    status = record("Status", common + [
        "uint32_t last_error", "int64_t received", "int64_t published", "int64_t overflows",
        "int64_t reconnects", "int64_t rejected"
    ])
    gen.bind_method(status, "state_name", "const char *", [])
    gen.bind_method(status, "error_message", "const char *", [])
    gen.end_class(status)

    frame = record("FrameBuffer", common + [
        "bool valid", "bool truncated", "int hand_count", "int64_t sequence",
        "int64_t frame_id", "int64_t timestamp_us", "double age_ms"
    ], construct=True)
    checked(frame, "get_hand", "leap::Hand", ["index"], "no hand at this index")
    gen.end_class(frame)

    tracker = record("Tracker", construct=True)
    gen.bind_method(tracker, "start", "bool", [])
    gen.bind_method(tracker, "stop", "void", [])
    gen.bind_method(tracker, "get_status", "leap::Status", [])
    gen.bind_method(tracker, "read_latest", "bool", ["leap::FrameBuffer &destination"])
    checked(tracker, "set_stale_timeout_ms", "void", ["ms"], "timeout must be positive")
    gen.end_class(tracker)

    gen.add_custom_init_code('''
    luaL_getmetatable(L, "LeapTracker");
    lua_pushcfunction(L, [](lua_State *L) -> int {
        lua_settop(L, 1);
        lua_getfield(L, 1, "stop");
        lua_pushvalue(L, 1);
        lua_call(L, 1, 0);
        return 0;
    });
    lua_setfield(L, -2, "__close");
    lua_pop(L, 1);
''')
    gen.finalize()

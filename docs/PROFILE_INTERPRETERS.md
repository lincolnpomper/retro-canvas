# Profile interpreters

A profile can name a Lua interpreter alongside its JSON file. The JSON defines
ROM identity, memory fields, and `guards`: field names read before and after the
full snapshot. If a guard changes, or the content or emulator pause state changes
during a read, the sample is discarded. RetroArch memory reads are not atomic.

The Lua file must return a function accepting `(values, emulator_state)`. The
first argument contains the integer fields from the profile and the second is
`PLAYING` or `PAUSED`. Return a state (`LIVE`, `PAUSED`, `MAP`, `WAITING`, or `HOLD`)
and, except for `WAITING`, a table of named integer or text values for the layout (text up to 128 bytes).
Values can be added to the supplied table. `WAITING` clears the current values.
`HOLD` requests the previous verified sample during a known transition, for at
most 15 seconds and only while the content identity and profile remain the same.
It never publishes a partially read snapshot. Disconnect, menus and unknown
states clear the retained sample. Recorded samples use `TRANSITION` while held.

Lua receives no direct access to emulator memory, the filesystem, network or
operating system; standard libraries are not loaded. Execution has instruction
and memory limits. An error or invalid output clears the sample. Scripts are
packaged beside their profiles and can express game-specific rules while memory
transport, ROM identification and snapshot checks stay in the application.

Profiles with an interpreter define `runtime.memory`: the supported RetroArch
read command, the original address base and the exclusive address limit.
`runtime.identity` defines accepted status core identifiers and/or memory checks;
all specified checks must pass after CRC identification. Each memory check has
an address, size and byte matches with offsets. The C++ runtime validates these
settings and applies them generically. For older profiles without `runtime`, the
application uses a read-only compatibility adapter to construct the former
system defaults in memory; it does not modify the user's profile files.

An experimental profile may define `indirect` fields relative to a guarded
pointer. The runtime bounds-checks and aligns the pointer, reads the pointed-to
fields twice, checks the specified indirect guards, and checks the base guards
and emulator status again. Invalid pointers and inconsistent samples clear the
display. FE8 uses this for the active unit; its lifecycle still needs validation.

The Super Mario World interpreter accepts normal gameplay and the mushroom
growth state and the shrinking animation after damage. In a macOS gameplay test, the panel remained live during growth
and cleared after a lost life and return to the map. It uses current memory
readings in these states; it does not cache old values. Death, menus, map, and
unrecognized transitions clear the panel. The shrinking change still needs a live gameplay check. Other power-up animations, pipe
transitions and behavior on physical hardware need further validation.

Metroid Fusion, Metroid: Zero Mission, and Super Metroid each have an interpreter
next to their profiles. They preserve the prior gameplay, map, pause, transition,
and value validation rules; their memory fields and ROM identity remain in JSON.

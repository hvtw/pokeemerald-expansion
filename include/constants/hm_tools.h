#ifndef GUARD_CONSTANTS_HM_TOOLS_H
#define GUARD_CONSTANTS_HM_TOOLS_H

// Hack: HM replacement tools (src/hm_tools.c). Shop stock indexes, in the
// order the Slateport outfitter stocks them.
#define HM_TOOL_CUTTERS     0
#define HM_TOOL_FLASHLIGHT  1
#define HM_TOOL_PICKAXE     2
#define HM_TOOL_WAILMER_RAFT 3
#define HM_TOOL_COUNT       4

// The outfitter's dive kit for the Wailmer Raft (Dive: Mind Badge, plus one).
#define HM_TOOLS_DIVE_KIT_BADGES 8
#define HM_TOOLS_DIVE_KIT_PRICE  20000

// Field effect argument for surfing or diving on the Wailmer Raft instead of
// with a Pokémon.
#define HM_TOOLS_NO_MON     6 // PARTY_SIZE

#endif // GUARD_CONSTANTS_HM_TOOLS_H

#ifndef GUARD_CONSTANTS_HM_TOOLS_H
#define GUARD_CONSTANTS_HM_TOOLS_H

// Hack: HM replacement tools (src/hm_tools.c). Shop stock indexes, in the
// order the Slateport outfitter lists them.
#define HM_TOOL_CUTTERS     0
#define HM_TOOL_FLASHLIGHT  1
#define HM_TOOL_PICKAXE     2
#define HM_TOOL_WAILMER_RAFT 3
#define HM_TOOL_COUNT       4

// Field effect argument for surfing on the Wailmer Raft instead of a Pokémon.
#define HM_TOOLS_NO_MON     6 // PARTY_SIZE

// Results of HMToolShop_Prepare.
#define HM_TOOL_SHOP_OK        0
#define HM_TOOL_SHOP_OWNED     1
#define HM_TOOL_SHOP_SHIPPING  2 // Not enough badges yet.
#define HM_TOOL_SHOP_NO_MONEY  3

#endif // GUARD_CONSTANTS_HM_TOOLS_H

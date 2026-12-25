#include "mpc_plugin.h"
#undef MPC_PLUGIN_ENTRY
#define MPC_PLUGIN_ENTRY(C) using MpcVst3PluginClass = C;
#include "Aesthetica.cpp"
#define MPC_VST3_NAME "Aesthetica"
#define MPC_VST3_VENDOR "ECHOSCAPE"
#define MPC_VST3_URL "https://www.thumpermusic.us"
#define MPC_VST3_VERSION "1.0.0"
#define MPC_VST3_SUBCATEGORIES "Fx"
#define MPC_VST3_CID (0xF47EC942, 0xBCDAFE1E, 0xE1A4A632, 0xB81594D6)
#include "mpc_vst3.h"

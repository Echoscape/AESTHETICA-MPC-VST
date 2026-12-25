#include "mpc_plugin.h"
#undef MPC_PLUGIN_ENTRY
#define MPC_PLUGIN_ENTRY(C) using MpcClapPluginClass = C;
#include "Aesthetica.cpp"
#define MPC_CLAP_ID "com.echoscape.aesthetica"
#define MPC_CLAP_NAME "Aesthetica"
#define MPC_CLAP_VENDOR "ECHOSCAPE"
#define MPC_CLAP_URL ""
#define MPC_CLAP_VERSION "1.0.0"
#define MPC_CLAP_DESCRIPTION "16 one-knob creative effects (mallsoft, cassette, VHS, glitch, dream shimmer...) with a Link mode to chain them."
#define MPC_CLAP_EFFECT_FEATURE CLAP_PLUGIN_FEATURE_MULTI_EFFECTS
#include "mpc_clap.h"

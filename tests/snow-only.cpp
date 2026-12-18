// Compile with -fsyntax-only. No application, login item or window is created.
#include "../snow-only/state.h"
using namespace flakes;

static_assert(plan(false,fresh,false)==Launch::registerOnce);
static_assert(plan(false,fresh,true)==Launch::run);
static_assert(plan(true,fresh,false)==Launch::exit);
static_assert(plan(true,on,true)==Launch::run);
static_assert(plan(false,on,true)==Launch::run);

// Removing the OS login item outside the app must be respected, too.
static_assert(plan(false,on,false)==Launch::run);
static_assert(plan(true,on,false)==Launch::exit);

// Permanent opt-out survives a stale OS item and future manual launches.
static_assert(plan(true,off,false)==Launch::exit);
static_assert(plan(true,off,true)==Launch::exit);
static_assert(plan(false,off,false)==Launch::run);
static_assert(plan(false,off,true)==Launch::run);
static_assert(plan(true,99,true)==Launch::exit);

// Pause follows the local calendar, including New Year, not a 24h timer.
static_assert(!paused(0,20261231));
static_assert(paused(20261231,20261231));
static_assert(!paused(20261231,20270101));
static_assert(!paused(20260630,20260701));

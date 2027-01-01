#pragma once
// Build identity, shown on the title screen, in the F10 overlay and in the log. The build scripts pass the commit
// (-DRUSTY_GIT) and tools/make_dist.sh names the package after RUSTY_VERSION; raise it for every build given out.
#define RUSTY_VERSION "0.8.1"
#define RUSTY_VERSION_RC 0,8,1,0          // the same for res/rusty.rc
#ifndef RUSTY_GIT
#define RUSTY_GIT "dev"
#endif

// ZenClient - the only place where the version is written. The launcher compares it with update.json of the repository.
#pragma once
#define ZEN_VERSION "2.9.3"
#define ZEN_REPO "anoplaymc/ZenClient"
#define ZEN_BRANCH "main"
// The beta channel of the launcher: another repository, every version of it is required.
#define ZEN_BETA_REPO "anoplaymc/ZenClient-Beta"
// The classic channel: the old ZenClient 1.0. Its own launcher is built with ZEN_CLASSIC_BUILD.
#define ZEN_CLASSIC_REPO "anoplaymc/ZenClient-Classic"
// config.ini written with a smaller number is ignored: raise it to reset everybody's settings with an update.
#define ZEN_SETTINGS 25

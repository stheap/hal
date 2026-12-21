#pragma once
#include "common.hpp"

namespace hal {

/// Records this process as a running deploy session; returns its number (1 for the first, then 2, 3 ..), 0 if it could not.
int sessionRegister(int port, const std::string& deckId, const std::string& title);
/// Forgets this process's session (also done when it is stopped with Ctrl-C or 'hal rm -s').
void sessionUnregister();
/// hal ls -s: running deploy sessions: number, deck, port.
int sessionsListCmd();
/// hal rm -s <number> | hal rm -s -a: stop deploy sessions.
int sessionsStopCmd(const std::vector<std::string>& args);

}  // namespace hal

#pragma once
///@file

#include "lix/libutil/file-descriptor.hh"
#include "lix/libutil/file-system.hh"
#include "lix/libutil/processes.hh"
#include "lix/libutil/sync.hh"
#include <cstdint>
#include <kj/async.h>

namespace nix {

class SSH
{
private:

    const std::string host;
    const std::optional<uint16_t> port;
    bool fakeSSH;
    const std::string keyFile;
    const std::string sshPublicHostKey;
    const bool compress;

    struct State
    {
        std::unique_ptr<AutoDelete> tmpDir;
    };

    Sync<State> state_;

    void addCommonSSHOpts(Strings & args);

public:
    SSH(const std::string & host,
        const std::optional<uint16_t> port,
        const std::string & keyFile,
        const std::string & sshPublicHostKey,
        bool compress);

    struct Connection
    {
        Pid sshPid;
        AutoCloseFD socket, stderrPipe;
    };

    std::unique_ptr<Connection> startCommand(const std::string & command);
};

/* Forward everything the remote side of an ssh connection writes to its stderr
 * to our own logger, at debug level. Used for stores that do not multiplex the
 * remote log messages into their protocol but run the remote in a mode that is
 * expected to log only diagnostics we're not interested in by default.
 */
kj::Promise<void> logSSHStderr(AutoCloseFD stderrPipe, std::string storeUri);

}

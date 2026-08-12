#include "lix/libstore/ssh-store.hh"
#include "lix/libstore/store-api.hh"
#include "lix/libstore/remote-store.hh"
#include "lix/libstore/remote-store-connection.hh"
#include "lix/libstore/worker-protocol.hh"
#include "lix/libutil/pool.hh"
#include "lix/libstore/ssh.hh"
#include "lix/libutil/result.hh"
#include "lix/libutil/strings.hh"
#include <memory>

namespace nix {

struct SSHStoreConfig : virtual RemoteStoreConfig, virtual CommonSSHStoreConfig
{
    using RemoteStoreConfig::RemoteStoreConfig;
    using CommonSSHStoreConfig::CommonSSHStoreConfig;

    const Setting<Path> remoteProgram{this, "nix-daemon", "remote-program",
        "Path to the `nix-daemon` executable on the remote machine."};

    const std::string name() override { return "Experimental SSH Store"; }

    std::string doc() override
    {
        return
          #include "ssh-store.md"
          ;
    }
};

class SSHStore final : public RemoteStore
{
    friend MustCallInit;

    SSHStoreConfig config_;

public:
    SSHStore(
        MustCallInit & w,
        kj::Badge<SSHStore>,
        const std::string & scheme,
        const std::string & host,
        SSHStoreConfig config
    )
        : Store(config)
        , RemoteStore(w, config)
        , config_(std::move(config))
        , host(host)
        , ssh(host, config_.port, config_.sshKey, config_.sshPublicHostKey, config_.compress)
    {
    }

    static kj::Promise<Result<std::optional<ref<Store>>>>
    open(const std::string & scheme, const Path & host, SSHStoreConfig config)
    try {
        MustCallInit init;
        auto store = make_ref<SSHStore>(init, kj::Badge<SSHStore>{}, scheme, host, std::move(config));
        TRY_AWAIT(init(store));
        co_return store;
    } catch (...) {
        co_return result::current_exception();
    }

    SSHStoreConfig & config() override
    {
        return config_;
    }
    const SSHStoreConfig & config() const override
    {
        return config_;
    }

    static inline const std::string scheme = "ssh-ng";

    std::string getUri() override
    {
        return scheme + "://" + host;
    }

    // FIXME extend daemon protocol, move implementation to RemoteStore
    kj::Promise<Result<std::optional<std::string>>> getBuildLogExact(const StorePath & path) override
    try {
        unsupported("getBuildLogExact");
    } catch (...) {
        return {result::current_exception()};
    }

protected:

    struct Connection : RemoteStore::Connection
    {
        // make sure this is destroyed last so the sshConn that feeds it dies first
        kj::Promise<void> logHandlerPromise{nullptr};
        std::unique_ptr<SSH::Connection> sshConn;

        ~Connection() noexcept = default;

        int getFD() const override
        {
            return sshConn->socket.get();
        }

        std::string connectErrorInfo() override
        {
            return chomp(drainFD(sshConn->stderrPipe.get(), false));
        }

        kj::Promise<void> logHandler(std::string storeUri)
        {
            return logSSHStderr(std::move(sshConn->stderrPipe), std::move(storeUri));
        }
    };

    kj::Promise<Result<void>> init();

    std::string host;

    SSH ssh;

    kj::Promise<Result<void>> setOptions(RemoteStore::Connection & conn) override
    {
        /* TODO Add a way to explicitly ask for some options to be
           forwarded. One option: A way to query the daemon for its
           settings, and then a series of params to SSHStore like
           forward-cores or forward-overridden-cores that only
           override the requested settings.
        */
        return {result::success()};
    };
};

kj::Promise<Result<void>> SSHStore::init()
try {
    auto conn = std::make_shared<Connection>();

    std::string command = config_.remoteProgram + " --stdio";
    if (config_.remoteStore.get() != "")
        command += " --store " + shellEscape(config_.remoteStore.get());

    conn->sshConn = ssh.startCommand(command);
    TRY_AWAIT(RemoteStore::initConnection(*conn));
    conn->logHandlerPromise = conn->logHandler(getUri());
    *(co_await connection.lock()) = conn;
    co_return result::success();
} catch (...) {
    co_return result::current_exception();
}

void registerSSHStore() {
    StoreImplementations::add<SSHStore, SSHStoreConfig>({SSHStore::scheme});
}

}

#include "lix/libstore/ssh-rpc-store.hh"
#include "lix/libstore/remote-fs-accessor.hh"
#include "lix/libstore/ssh.hh"
#include "lix/libstore/ssh-store.hh"
#include "lix/libstore/store-api.hh"
#include "lix/libstore/uds-remote-store.hh"
#include "lix/libutil/async.hh"
#include "lix/libutil/error.hh"
#include "lix/libutil/result.hh"
#include "lix/libutil/strings.hh"

#include <chrono>
#include <memory>
#include <optional>

namespace nix {

struct SSHRpcStoreConfig : UDSRemoteStoreConfig, virtual CommonSSHStoreConfig
{
    SSHRpcStoreConfig(const Params & params)
        : StoreConfig(params)
        , LocalFSStoreConfig(params)
        , RemoteStoreConfig(params)
        , CommonSSHStoreConfig(params)
        , UDSRemoteStoreConfig(params)
    {
    }

    const Setting<Path> remoteProgram{
        this, "nix-store", "remote-program", "Path to the `nix-store` executable on the remote machine."
    };

    const std::string name() override { return "Experimental SSH RPC Store"; }

    std::string doc() override
    {
        return
          #include "ssh-rpc-store.md"
          ;
    }
};

/**
 * A store that talks the rpc protocol to a `nix-store --rpc` running on the
 * other end of an ssh connection, the way `LegacySSHStore` talks the serve
 * protocol to a `nix-store --serve`.
 */
class SSHRpcStore final : public RpcRemoteStore
{
    friend MustCallInit;

    SSHRpcStoreConfig config_;
    std::string host;
    SSH ssh;

    struct Connection : RpcRemoteStore::Connection
    {
        // make sure this is destroyed last so the sshConn that feeds it dies first
        kj::Promise<void> logHandlerPromise{nullptr};
        std::unique_ptr<SSH::Connection> sshConn;

        ~Connection() noexcept = default;
    };

public:
    static inline const std::string scheme = "ssh-rpc";

    SSHRpcStore(MustCallInit & w, Badge b, const std::string & host, SSHRpcStoreConfig config)
        : Store(config)
        , RemoteStore(w, config)
        , RpcRemoteStore(w, b, config, std::nullopt)
        , config_(std::move(config))
        , host(host)
        , ssh(host, config_.port, config_.sshKey, config_.sshPublicHostKey, config_.compress)
    {
    }

    static kj::Promise<Result<std::optional<ref<Store>>>>
    open(const std::string & scheme, const Path & host, SSHRpcStoreConfig config)
    try {
        MustCallInit init;
        auto store = make_ref<SSHRpcStore>(init, badge(), host, std::move(config));
        TRY_AWAIT(init(store));
        co_return store;
    } catch (...) {
        co_return result::current_exception();
    }

    SSHRpcStoreConfig & config() override { return config_; }
    const SSHRpcStoreConfig & config() const override { return config_; }

    std::string getUri() override
    {
        return scheme + "://" + host;
    }

    // The remote store lives on another machine, so we can't reach it through
    // the local filesystem the way `UDSRemoteStore` does.
    ref<FSAccessor> getFSAccessor() override
    {
        return RemoteStore::getFSAccessor();
    }

    // Indirect roots are symlinks on the *client* side, which the remote store
    // can neither see nor keep alive.
    kj::Promise<Result<void>> addIndirectRoot(const Path & path) override
    try {
        unsupported("addIndirectRoot");
    } catch (...) {
        return {result::current_exception()};
    }

    kj::Promise<Result<void>> repairPath(const StorePath & path) override
    try {
        unsupported("repairPath");
    } catch (...) {
        return {result::current_exception()};
    }

    // We do not forward our local settings. Remote machine comes with its
    // opinion about settings.
    kj::Promise<Result<void>> setOptions() override
    {
        return {result::success()};
    }

    kj::Promise<Result<void>> setOptions(RemoteStore::Connection & conn) override
    {
        return {result::success()};
    }

private:
    kj::Promise<Result<void>> init()
    try {
        auto conn = std::make_shared<Connection>();
        conn->startTime = std::chrono::steady_clock::now();

        std::string command = config_.remoteProgram + " --rpc";
        if (config_.remoteStore.get() != "") {
            command += " --store " + shellEscape(config_.remoteStore.get());
        }

        conn->sshConn = ssh.startCommand(command);

        // the socket is handed to the rpc machinery (kj), which will keep it
        // alive for as long as this store lives. Errors will come back on stderr.
        try {
            if (!TRY_AWAIT(prepareRpcConnection(std::move(conn->sshConn->socket), *conn))) {
                throw Error(
                    "'%s --rpc' on '%s' does not speak a protocol we understand",
                    config_.remoteProgram,
                    host
                );
            }
        } catch (Error & e) {
            std::string msg = chomp(drainFD(conn->sshConn->stderrPipe.get(), false));
            throw Error("cannot connect to %s: %s (%s)", getUri(), e.msg(), msg);
        }

        conn->logHandlerPromise = logSSHStderr(std::move(conn->sshConn->stderrPipe), getUri());
        *(co_await connection.lock()) = conn;
        co_return result::success();
    } catch (...) {
        co_return result::current_exception();
    }
};

void registerSSHRpcStore()
{
    StoreImplementations::add<SSHRpcStore, SSHRpcStoreConfig>({SSHRpcStore::scheme});
}

}

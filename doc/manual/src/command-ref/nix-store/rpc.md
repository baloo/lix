# Name

`nix-store --rpc` - serve local Nix store using the RPC protocol

# Synopsis

`nix-store` `--rpc`

# Description

The operation `--rpc` provides access to the Nix store over stdin and stdout
using the experimental RPC protocol, and is intended to be used as a means of
providing Nix store access to a restricted ssh user. It is the counterpart of
the [`ssh-rpc://` store](@docroot@/command-ref/new-cli/nix3-help-stores.md),
which runs it on the remote machine.

Unlike [`nix-store --serve`](./serve.md), which speaks the much more limited
serve protocol, this exposes the full store rpc protocol, the same one the Nix
daemon speaks over UDS.

If the store to be served is a daemon (the usual case for an unprivileged ssh
user), the connection is simply forwarded to that daemon. The daemon then sees
the credentials of the user running `nix-store --rpc` and applies its own
[`trusted-users`](@docroot@/command-ref/conf-file.md#conf-trusted-users) and
[`allowed-users`](@docroot@/command-ref/conf-file.md#conf-allowed-users)
settings to the connection, exactly as it would for a local client.

Otherwise the store is served by this process directly, and the client is
trusted unconditionally.

This operation requires the `rpc-sockets` experimental feature to be enabled on
the machine serving the store.

{{#include ./opt-common.md}}

{{#include ../opt-common.md}}

{{#include ../env-common.md}}

# Examples

To turn a host into a build server, the `authorized_keys` file can be used to
provide build access to a given SSH public key:

```console
$ cat /root/.ssh/authorized_keys
command="nix-store --rpc" ssh-ed25519 AAA...
```

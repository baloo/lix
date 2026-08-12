R"(

**Store URL format**: `ssh-rpc://[username@]hostname[?port=42069]`

Experimental store type that allows full access to a Nix store on a remote
machine, like `ssh://`, but using the experimental RPC protocol instead of
the legacy wire protocol.

The remote machine must run a Lix that supports this protocol, and must have
the `rpc-sockets` experimental feature enabled. Unprivileged remote users are
supported: `nix-store --rpc` forwards the connection to the remote daemon,
which applies its own access control to it. The store runs

```console
nix-store --rpc
```

on the remote side. Restricted ssh users can be given access to a store like
this by setting a forced command in `authorized_keys`:

```console
$ cat /root/.ssh/authorized_keys
command="nix-store --rpc" ssh-ed25519 AAA...
```

Note that the `protocol` setting inherited from the `unix://` store type has no
effect here; the protocol is always the one spoken by `nix-store --rpc`.

)"

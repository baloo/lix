---
synopsis: "Add `nix-store --rpc` and the `ssh-rpc://` store"
category: Features
credits: [baloo]
---

The new `nix-store --rpc` operation serves a store over stdin and stdout using the experimental RPC
protocol, the same way `nix-store --serve` does for the much more limited serve protocol. It requires
the `rpc-sockets` experimental feature to be enabled on the machine serving the store. If the store
it is asked to serve is a daemon it forwards the connection to that daemon, which then applies its
usual `trusted-users`/`allowed-users` policy to the connecting user.

The matching new store type `ssh-rpc://` connects to such a store over ssh, running `nix-store --rpc`
on the remote machine.

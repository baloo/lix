from pathlib import Path

import pytest

from testlib.fixtures.file_helper import File, with_files
from testlib.fixtures.nix import Nix, NixDaemon


def _store_url(nix: Nix) -> str:
    remote_program = Path(nix.env.dirs.nix_bin_dir) / "nix-store"
    return f"ssh-rpc://localhost?remote-store=local&remote-program={remote_program}"


@with_files({"hello": File("hello")})
def test_ssh_rpc_store(nix: Nix):
    """
    `ssh-rpc://` runs `nix-store --rpc` on the other side of an ssh connection
    and talks the rpc protocol to it.
    """

    nix.settings.add_xp_feature("nix-command")
    # the serving side needs this too, and inherits it through NIX_CONFIG
    nix.settings.add_xp_feature("rpc-sockets")

    store = _store_url(nix)

    ping = nix.nix(["store", "ping", "--store", store]).run().ok()
    assert "Trusted: 1" in ping.stderr_s

    out = nix.nix(["store", "add-path", "--store", store, "hello"]).run().ok().stdout_plain
    assert Path(out).read_text() == "hello"


@pytest.mark.no_daemon
@pytest.mark.parametrize("daemon", ["lix-xp-1"], indirect=True)
@with_files({"hello": File("hello")})
def test_ssh_rpc_store_proxies_to_daemon(nix: Nix, daemon: NixDaemon):
    """
    when the remote store is a daemon, `nix-store --rpc` forwards the connection
    to it instead of serving the store itself.
    """

    nix.settings.add_xp_feature("nix-command", "rpc-sockets")

    with daemon(nix) as client:
        remote_program = Path(client.env.dirs.nix_bin_dir) / "nix-store"
        store = f"ssh-rpc://localhost?remote-program={remote_program}"

        out = client.nix(["store", "add-path", "--store", store, "hello"]).run().ok().stdout_plain
        assert Path(out).read_text() == "hello"


def test_ssh_rpc_store_needs_xp_feature(nix: Nix):
    """
    without `rpc-sockets` on the serving side we can't connect, and the error
    the remote printed should make it to the user.
    """

    nix.settings.add_xp_feature("nix-command")

    cmd = nix.nix(["store", "ping", "--store", _store_url(nix)]).run()
    cmd.expect(1)
    assert "cannot connect to ssh-rpc://localhost" in cmd.stderr_s
    assert "rpc-sockets" in cmd.stderr_s

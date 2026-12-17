# SPDX-License-Identifier: GPL-3.0-or-later
"""Run the packaged relay protocol locally with the old app socket occupied."""
import array
import errno
import os
import socket
import subprocess
import sys


def test_relay(binary):
    host, relay = socket.socketpair(socket.AF_UNIX, socket.SOCK_SEQPACKET)
    with host, relay, socket.socket(socket.AF_UNIX, socket.SOCK_SEQPACKET) as panel, \
            socket.socket(socket.AF_UNIX, socket.SOCK_SEQPACKET) as old:
        try:
            old.bind(b"\0idroid-display")
            old.listen()
        except OSError as error:
            if error.errno != errno.EADDRINUSE:
                raise
        panel.bind(b"\0dev.iwinter.panel.display.%d" % os.getuid())
        panel.listen()
        panel.settimeout(4)
        host.settimeout(4)
        child = subprocess.Popen([binary, str(relay.fileno())], pass_fds=(relay.fileno(),))
        try:
            relay.close()
            peer, _ = panel.accept()
            with peer, open(os.devnull, "rb") as file:
                peer.settimeout(4)
                host.sendmsg([b"IDFR"], [(socket.SOL_SOCKET, socket.SCM_RIGHTS,
                                         array.array("i", [file.fileno()]))])
                packet, fds, _, _ = peer.recvmsg(64, socket.CMSG_SPACE(4))
                assert packet == b"IDFR" and len(fds) == 1
                level, kind, data = fds[0]
                assert (level, kind) == (socket.SOL_SOCKET, socket.SCM_RIGHTS)
                received, = array.array("i", data)
                with os.fdopen(received, "rb") as passed:
                    assert os.path.samestat(os.fstat(passed.fileno()), os.fstat(file.fileno()))
                peer.sendall(b"IDRL")
                assert host.recv(64) == b"IDRL"
                host.close()
                assert child.wait(timeout=4) == 0
        finally:
            if child.poll() is None:
                child.kill()
                child.wait()


if __name__ == "__main__":
    test_relay(sys.argv[1])
    print("Display relay: separate socket, FD and reply OK")

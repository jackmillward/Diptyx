# SPDX-License-Identifier: MIT
#
# Copyright © 2026 Keith Packard
#
# Permission is hereby granted, free of charge, to any person obtaining a copy of this
# software and associated documentation files (the "Software"), to deal in the Software
# without restriction, including without limitation the rights to use, copy, modify, merge,
# publish, distribute, sublicense, and/or sell copies of the Software, and to permit persons
# to whom the Software is furnished to do so, subject to the following conditions:
#
# The above copyright notice and this permission notice shall be included in all copies or
# substantial portions of the Software.
#
# THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR IMPLIED,
# INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY, FITNESS FOR A PARTICULAR
# PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE
# FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR
# OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER
# DEALINGS IN THE SOFTWARE.

"""Mount the Diptyx's card on a folder, over USB, while the device is in use.

  diptyx mount DIR      mount the card on DIR
  diptyx mount -u DIR   unmount it

The Diptyx serves its card as 9P2000.L on its second USB serial port, and Linux mounts that
with its own 9P client (the 9p and 9pnet_fd modules), reading and writing the port as a file
(trans=fd). Mounting needs root: the command runs mount through sudo unless already root.
Files appear owned by whoever reads them (access=user). The firmware stays the card's only
writer, so the card cannot be damaged by two systems writing it at once; its own data
(book_data) is not shown, and the book open on the device cannot be replaced or deleted.
Books added or removed join the library at once, and fonts a few seconds after they stop
arriving, while the device shows its menus.
"""

import argparse
import os
import shlex
import shutil
import subprocess
import sys

from . import console


def mount_main(argv=None):
    ap = argparse.ArgumentParser(prog="diptyx mount", description=__doc__.split("\n\n", 1)[1],
                                 formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("-u", "--unmount", action="store_true", help="unmount the card")
    ap.add_argument("--msize", type=int, default=16384, help="largest 9P message (default 16384)")
    ap.add_argument("dir", metavar="DIR")
    args = ap.parse_args(argv)
    sudo = [] if os.geteuid() == 0 else ["sudo"]
    if args.unmount:
        return subprocess.call(sudo + ["umount", args.dir])
    port = console.find_files_port()
    if not port:
        sys.exit("no Diptyx file server found on USB: connect the Diptyx (firmware 1.2.0+keithp4 or later)")
    if not os.path.isdir(args.dir):
        sys.exit(f"{args.dir}: not a folder")
    # The package's mount(8) helper opens the port as the kernel needs it; without it (run
    # from the source), a shell does, as sudo gives it a terminal of its own.
    helper = shutil.which("mount.diptyx", path=os.pathsep.join(["/usr/sbin", "/sbin", os.environ.get("PATH", "")]))
    if helper:
        return subprocess.call(sudo + ["mount", "-t", "diptyx", os.path.realpath(port), os.path.abspath(args.dir)])
    p, d = shlex.quote(os.path.realpath(port)), shlex.quote(os.path.abspath(args.dir))
    options = f"trans=fd,rfdno=3,wfdno=3,version=9p2000.L,msize={args.msize},access=user"
    # The port stays open in the kernel's 9P client after this shell exits. TIOCEXCL makes
    # any later open of it fail (EBUSY), so no other program can take the kernel's replies.
    excl = shlex.quote(sys.executable) + " -c 'import fcntl, termios; fcntl.ioctl(3, termios.TIOCEXCL)'"
    script = f"exec 3<>{p} && stty -F {p} raw -echo -ixon && {excl} && mount -t 9p -o {options} diptyx {d}"
    return subprocess.call(sudo + ["sh", "-c", script])

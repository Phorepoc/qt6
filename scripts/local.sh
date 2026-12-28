# Copyright The Phorepoc Authors
# SPDX-License-Identifier: AGPL-3.0-only
#
# local.sh -- sourced by the scripts that run on the PC (Git Bash on Windows, or Linux): where things are. A file scripts/local.env, which
# is not in git, can set any of these names to something else.
Q=$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)	# this repository
QW=$(cd "$Q" && { pwd -W 2>/dev/null || pwd; })		# the same path as Docker and VirtualBox want it
IMAGE=qt6-build:latest		# scripts/image/Dockerfile
VOLUME=qt6-w			# the work volume: sources, build trees, results
SYSTEM_TREE=			# the build of the 64-bit system: a directory or a Docker volume that holds pdk/, core/ and build/ ...
TREE=/w				# ... and where these three are in it (the container sees SYSTEM_TREE as /w)
CXXRT=				# a checkout of Phorepoc/cxxrt
VM=Phorepoc-qt6			# the virtual machine vm.sh makes and uses, no other
VBOXMANAGE=VBoxManage
[ -x "/c/Program Files/Oracle/VirtualBox/VBoxManage.exe" ] && VBOXMANAGE="/c/Program Files/Oracle/VirtualBox/VBoxManage.exe"
# drun SECONDS NAME ARGS... -- docker run with a name and a time limit
drun() {
	local limit=$1 name=$2; shift 2
	docker rm -f "$name" > /dev/null 2>&1
	MSYS_NO_PATHCONV=1 timeout "$limit" docker run --rm --name "$name" "$@"
}
[ -f "$Q/scripts/local.env" ] && . "$Q/scripts/local.env"

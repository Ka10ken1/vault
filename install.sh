#!/bin/sh
# Installs Vault for you only, so it needs no root. Run it again to update.
#
#   ./install.sh            test, build and install
#   ./install.sh --remove   remove the program, but keep your passwords
set -eu

data_home=${XDG_DATA_HOME:-$HOME/.local/share}
program=$HOME/.local/bin/vault
launcher=$data_home/applications/vault.desktop
icon=$data_home/icons/hicolor/scalable/apps/vault.svg
passwords=$data_home/vault # only ever mentioned, never changed

fail()
{
    echo "install.sh: $1" >&2
    exit 1
}

# Our launcher names the program, so this tells our "vault" from anybody else's.
is_installed()
{
    grep -qsxF "Exec=\"$program\"" "$launcher"
}

# Puts what it reads in place in one step, so that a running Vault is not disturbed
# and a failure leaves the old file.
place()
{
    mode=$1
    target=$2
    mkdir -p "$(dirname "$target")"
    cat > "$target.new"
    chmod "$mode" "$target.new"
    mv -f "$target.new" "$target"
}

build()
{
    command -v make > /dev/null || fail "make is missing"
    jobs=$(getconf _NPROCESSORS_ONLN)
    echo "Testing..."
    make -s -j "$jobs" test || fail "a test failed, so nothing was installed"
    echo "Building..."
    make -s -j "$jobs" build/vault || fail "building failed, so nothing was installed"
}

install_vault()
{
    if [ -e "$program" ] && ! is_installed
    then
        fail "$program already exists and is not this Vault"
    fi
    build
    place 644 "$icon" < desktop/vault.svg
    # The full path, because the desktop may not look for programs in ~/.local/bin.
    sed "s|@PROGRAM@|$program|" desktop/vault.desktop | place 644 "$launcher"
    place 755 "$program" < build/vault

    echo "Installed. Open Vault from your app launcher."
    echo "If Vault is open now, close it and open it again to use the new version."
}

remove_vault()
{
    is_installed || fail "Vault is not installed"
    rm -f "$program" "$icon" "$launcher"
    echo "Removed. Your passwords are still in $passwords"
}

[ "$(id -u)" -ne 0 ] || fail "run this as yourself, without sudo"
cd "$(dirname "$0")"

case "$#:${1-}" in
    0:) install_vault ;;
    1:--remove) remove_vault ;;
    *) fail "use ./install.sh or ./install.sh --remove" ;;
esac

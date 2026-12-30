<p align="center">
  <img src="desktop/vault.svg" width="128" alt="Vault icon">
</p>

<h1 align="center">Vault</h1>

<p align="center">A simple password manager for Linux, written in C with no external libraries.</p>

## Install

You need Linux with a Wayland desktop, `gcc`, `make` and `curl`. Run:

```
curl -fsSL https://raw.githubusercontent.com/Ka10ken1/vault/master/install.sh | bash
```

Then open **Vault** from your app launcher.

**Update:** run the same command again.

**Remove** (your passwords stay):

```
curl -fsSL https://raw.githubusercontent.com/Ka10ken1/vault/master/install.sh | bash -s -- --remove
```

If you have the code already, `./install.sh` and `./install.sh --remove` do the same.

## Use

1. Choose a master password. **If you forget it, nobody can open your vault.**
2. Click **New** to add a password.
3. Type to search, then press **Enter** to copy the password.

The clipboard is emptied after 20 seconds, and Vault locks after 5 minutes without use.

## Your passwords

They are in one encrypted file on your computer, and are never sent anywhere:

```
~/.local/share/vault/vault.vault
```

Older versions are in the `backups` folder next to it. To restore one, close Vault and
copy it over `vault.vault`.

Copy `vault.vault` to a USB stick now and then, in case your disk breaks.

## The code

| Folder | What it does |
|---|---|
| `app` | the screens you see |
| `ui` | windows, buttons and text |
| `store` | saves and opens the vault file |
| `crypto` | encryption |
| `tests` | checks that it all works: `make test` |
| `desktop` | the icon and the launcher entry |

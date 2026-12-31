# No Catch-Up

Turns off catch-up in GTA VI races. No menu, no settings. Game build 1.0.2.1.

| File | What it does |
| --- | --- |
| `no_catchup.asi` | Stops your opponents' catch-up (rubber banding). |
| `no_catchup.luau` | Turns off slipstream, for you and your opponents. |

## Install (VISE)

1. Close the game.
2. Put `no_catchup.asi` in the `plugins` folder next to your runner `.exe`.
3. Put `no_catchup.luau` in the `scripts` folder there.
4. Start the game.

Get `no_catchup.asi` from the Releases page. `plugins/no_catchup.log` shows
whether it is working.

To remove it, delete the two files and the log.

## Build

With MinGW-w64: `cd src && sh build.sh`. The result is `build/no_catchup.asi`.

## Credits and license

Based on [Formula GTA](https://github.com/pancakeofwallst/formulagta) by
pancakeofwallst. GNU GPL, version 3 or later. See `LICENSE` and
`THIRD_PARTY_NOTICES.md`.
portwatch-verify-u2cmepeupbkd

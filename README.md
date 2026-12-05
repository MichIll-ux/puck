# Puck

![Puck showing a finished, a scheduled, and a live game](docs/screenshot.png)

The NHL game day at a glance: every game with its score, shots on goal, and
status (start time in your time zone, live period and clock, final, overtime,
shootout). Live games refresh every 30 seconds, the current game day every
five minutes. Data comes from the public `api-web.nhle.com` score endpoint.

Puck follows the Omarchy theme accent, window rounding, and language live.
Until a language is picked under Setup > Language, it uses the system locale.

## Keys

| Key           | Action                 |
|---------------|------------------------|
| ← / H         | Previous day           |
| → / L         | Next day               |
| T             | Current game day       |
| Space / R     | Refresh                |
| ?             | Show or hide shortcuts |
| Q             | Quit                   |

## Build

```sh
bin/build      # build/puck
bin/test       # Qt Test, offscreen
bin/install    # makepkg -fsi, puts Puck in the app launcher
```

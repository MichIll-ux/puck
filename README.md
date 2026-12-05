# Puck

![Puck showing a finished, a scheduled, and a live game with German players](docs/screenshot.png)

The NHL game day at a glance: every game with its score, shots on goal, and
status (start time in your time zone, live period and clock, final, overtime,
shootout). Live games refresh every 30 seconds, the current game day every
five minutes. Data comes from the public `api-web.nhle.com` score endpoint.

Every game also lists the German players of both teams with their line from
the box score: goals, assists, plus-minus, shots, and ice time for skaters;
saves and the decision for goalies; or that they sat out. The API publishes
the country of birth, not the nationality, so "German" means born in Germany.

Puck follows the Omarchy theme accent, window rounding, and language live.
Until a language is picked under Setup > Language, it uses the system locale.

## Keys

| Key           | Action                 |
|---------------|------------------------|
| ← / H         | Previous day           |
| → / L         | Next day               |
| T             | Current game day       |
| N             | Next game day          |
| ↑ ↓ / J K     | Scroll                 |
| Space / R     | Refresh                |
| ?             | Show or hide shortcuts |
| Q             | Quit                   |

## Build

```sh
bin/build      # build/puck
bin/test       # Qt Test, offscreen
bin/install    # makepkg -fsi, puts Puck in the app launcher
```

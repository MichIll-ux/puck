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

Click a game that has started (or focus it with Tab and press Enter) to see
its goals period by period: scorer, assists, time, the score after each goal,
and whether it was a power play, short-handed, empty-net or penalty-shot goal.
A running game's goals refresh with the scores.

The statistics center (S, or the bars in the header) has six tabs: both
conference tables with a mark for the teams in a playoff position, the top 50
in points, goals and assists, and the top 10 goalies by wins with save
percentage and goals-against average, and the German players in the AHL. With it open, ← → change the tab. The
tables come from the `api-web.nhle.com` standings and leaders endpoints, the
goalies from the league's statistics service at `api.nhle.com`.

The AHL tab lists every player born in Germany with the current AHL season's
numbers: games, goals, assists, points, plus-minus, penalty minutes and shots
for skaters; games, record, save percentage, goals-against average and
shutouts for goalies. The AHL has no public API of its own; the numbers come
from the statistics feed behind the AHL's own stats site (HockeyTech), which
publishes the birthplace as "Town, Country" and no country field, so Germany
is recognized by that text. The feed is large, so it is only fetched once the
tab opens and kept for 15 minutes. It needs the key the AHL's site itself
uses; `PUCK_AHL_KEY` overrides it if the feed ever changes.

Puck follows the Omarchy theme accent, window rounding, and language live.
Until a language is picked under Setup > Language, it uses the system locale.

## Keys

| Key           | Action                   |
|---------------|--------------------------|
| ← / H         | Previous day             |
| → / L         | Next day                 |
| T             | Current game day         |
| N             | Next game day            |
| ↑ ↓ / J K     | Scroll                   |
| Space / R     | Refresh                  |
| Enter         | Show the goals of a game |
| S             | Statistics               |
| Esc           | Close                    |
| ?             | Show or hide shortcuts   |
| Q             | Quit                     |

## Build

```sh
bin/build      # build/puck
bin/test       # Qt Test, offscreen
bin/install    # makepkg -fsi, puts Puck in the app launcher
```

# Custom jobs

A custom job is a side job that you write yourself, in one text file. No programming, no tools. If you would rather click it together: launcher,
"Mods", "Make your own mod", page "Side jobs". It writes exactly this file. Jobs need the Remaster.

    mods\jobs\<id>\job.ini                 a single job
    mods\<your mod>\jobs\<id>\job.ini      a job that belongs to a mod

`<id>` is the name of the folder: only `a-z`, `0-9` and `_`, at most 24 of them. The number of times a player finished the job is
kept under this name, so do not change it later. If the same id exists twice, the one in `mods\jobs` counts.

The person (or mark) of the job shows up when the player comes near its start. He walks up, presses the key for side jobs
(`[SideJobs]` in `usm_modern.ini`), reads the text, presses it again, and the steps run one after the other.

## A complete example

    [Job]
    Name=Noise in the yard
    Start=-945 1.1 -774
    Giver=woman
    Intro=There is a fight in our yard. Could you calm them down?

    [Step1]
    Type=fight
    Place=-945 1.1 -760
    Enemies=yancy_thug 3

## How the file is written

- Plain text, saved as UTF-8. Accented letters of western Europe work, all others appear as `?`.
- `[Section]`, then `Key=Value` lines. Upper and lower case do not matter for sections, keys and names.
- A comment is a line of its own that begins with `;` or `#`. Behind a value it would become part of the value.
- `[Job]` comes first, then `[Step1]`, `[Step2]` ... without a gap, at most 12.
- A key that does not exist, or does not belong to this type of step, is a fault. So typing errors are found.
- A file with a fault is left out completely. The reason is in `usm_modern.log`:
  `[CustomJobs] my_job/job.ini line 12: unknown Type 'figth', possible: goto, race, ...`

**Places** are three numbers `x y z` in metres. `y` is the height, and it is the height of the *ground* there.
x and z go from -3000 to 3000, y from -100 to 600. Several places are separated by `;`.

## Finding places

In `usm_modern.ini`, section `[CustomJobs]`:

- `Edit=1`: made for writing jobs. F9 writes the place where Spider-Man stands to `usm_places.txt` beside the game
  (`x y z ; time, district, on the ground`): copy the three numbers. The files are read again about two seconds after you save them (not
  while a job runs), the first fault is shown on the screen, a finished job can be repeated after a few seconds, and with
  `Log=1` the log says for each point how far away the ground is. Set it back to 0 when you are finished.
- `PlaceKey=`: another key for the places, for example `F7`. It then works without `Edit=1` too.

Stand on the ground when you press the key. "in the air" in the line means there was nothing below.

## [Job]

| Key | Needed | Values | Without it |
|---|---|---|---|
| `Name` | yes | up to 40 letters | |
| `Start` | yes | a place, where the person stands | |
| `Intro` | yes | up to 240 letters, what the person says | |
| `Author` | | up to 40 letters, not shown in the game | |
| `Giver` | | see "People", or `none`: only a mark in the air | `man` |
| `Done` | | up to 240 letters, shown at the end | only the heading |
| `Failed` | | up to 240 letters, shown when the time is up | "The time is up" |
| `Tokens` | | whole number 0 to 10 | 5 |
| `Repeat` | | 1 = can be done again, 0 = only once per savegame | 1 |
| `Hero` | | `spider`, or `any` (also as Venom, where the free city allows it) | `spider` |
| `TimeOfDay` | | `any`, `day` (6 to 19 o'clock), `night` | `any` |

**Tokens** are paid in full the first time. Every time after that pays a third (rounded up). After a success the job rests
for three minutes, after a failure for half a minute.

## [Step1] to [Step12]

Every step has:

| Key | Values | Without it |
|---|---|---|
| `Type` | `goto`, `race`, `collect`, `fight`, `deliver` or `wait` | needed |
| `Text` | up to 80 letters, the order at the top of the screen, better below 40 | a standard text in the language of the game |
| `Seconds` | time limit, 0 to 1800, 0 = none. With `wait`: how long to stay, 1 to 120 | 0, with `wait` 5 |

The other keys depend on the type:

| Type | What the player does | Keys (without them) |
|---|---|---|
| `goto` | reach a place | `Place` needed, `Radius` 2 to 50 (5) |
| `race` | swing through rings, in this order | `Points` needed, 2 to 40; `Radius` 4 to 30 (8) |
| `collect` | pick up things, in any order | `Points` needed, 1 to 20; `Item` (briefcase); `Radius` 2 to 20 (4) |
| `fight` | beat everybody | `Place` and `Enemies` needed; `Waves` 1 to 6; `Radius` 2 to 12 (5), how far they stand apart |
| `deliver` | carry something to somebody | `Place` needed; `Item` (briefcase); `To` (man), one of the people or `none`; `Radius` 2 to 20 (4.5) |
| `wait` | stay at a place without leaving it | `Place` needed; `Radius` 2 to 50 (8) |

Rings of a race are not at the ground: give the height at which the player shall fly through. The first ring of a race starts no clock,
the clock runs from the beginning of the step.

### Enemies

`Enemies=yancy_thug 3, yancy_boss 1` is one group: a kind, a space, how many (1 if left out), kinds separated by commas.
At most 8 in one group and at most 6 different kinds in one job.

- Several waves that differ: separate the groups by `;`. `Enemies=yancy_thug 3; yancy_thug 2, yancy_boss 1` is two waves.
- The same group several times: `Enemies=yancy_thug 3` with `Waves=3`.

The next wave comes when everybody of the last one is beaten. They appear once the player is closer than 60 m.

| Kind | Rollers (`rollers_`) | Yancy Street (`yancy_`) | Die-Caste (`diecaste_`) | Mei Hua (`meihua_`) |
|---|---|---|---|---|
| Home | Midtown | Queens | Uptown | Downtown |
| `..._thug` | shock rod | large knife | knife | tonfa |
| `..._gunner` | pistol | sawed-off shotgun | pistol | hatchet, no gun |
| `..._tough` | automatic rifle | baseball bat | assault rifle | mace |
| `..._tough_gunner` | grenade launcher | combat shotgun | rocket launcher | submachine gun |
| `..._boss` | energy weapon | flamethrower | energy weapon | sword and grenades |

How they look:

- **Rollers**: yellow jackets and blond hair or caps (thug, gunner), broad men in dark vests with yellow, gloves and boots (tough and up).
- **Yancy Street**: skinheads and mohawks in black shirts and jeans, tattooed arms, the stronger ones with heavier jackets.
- **Die-Caste**: olive jackets, caps and army trousers, a big man in an open vest (tough), the boss in grey armour.
- **Mei Hua**: black suits, bare chests with red or black trousers, black fighting clothes, the boss in a long red and dark coat.

All of them can fight anywhere, not only at home. The game has room for about three kinds of different gangs, or one whole gang,
together with two people and one thing. Six kinds from three gangs do not fit: the job is then not offered and the log says so. The rocket and grenade launchers are hard: one or two are plenty.

### People

For `Giver` and `To`: `man`, `woman`, `businessman`, `jogger`, `owner` (of a shop), `vendor`, `student`, `worker`, `child`, or `none`.

### Things

For `Item`: `briefcase`, `shopping` (bag), `purse`, `moneybag`, `balloon` (red), `balloon_spidey`.

## When a job ends early

- **Failed**: the time is up, or the player is much farther from the target than at the beginning of the step (one and a half
  times the way plus 150 m, at least 300 m) for 10 seconds. A countdown warns him.
- **Cancelled**, without a penalty: a mission or race starts, the hero is beaten, fast travel, back to the menu.

A running job is never written into the savegame. How often each job was done is in `usm_custom_jobs.ini`, for each savegame slot.

## Common mistakes

| What happens | Why |
|---|---|
| Nobody is there | The file has a fault (look into `usm_modern.log`), `Hero` or `TimeOfDay` does not fit, the job was done and `Repeat=0`, or it still rests |
| The person floats or stands in the floor | The `y` of `Start` is not the ground. Take the place with the key |
| "a place is three numbers" | A comma as decimal point: write `1.5`, not `1,5` |
| "neither [Section] nor Key=Value" | A text goes over two lines. It has to be one line |
| "unknown or not possible here: 'place'" | `race` and `collect` want `Points`, all others `Place` |
| Enemies stand in a wall or on a car | Too little room. Choose an open place or a smaller `Radius` |
| "needs more memory" in the log | Too many different kinds of enemies, people and things in one job, see "Enemies" |
| The job cannot be reached | Test it: play it once from the beginning to the end before you give it to others |

At most 200 jobs are read.

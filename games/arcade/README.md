# NEON ARCADE

Seven games for the **WEMOS LOLIN S3 Mini Pro** (ESP32-S3FH4R2, 0.85" 128×128 LCD, QMI8658 motion sensor, three buttons, RGB LED). They are NEON RUN, NEON HOP (Frogger), NEON STACK (Stacker), ORBIT (Super Hexagon), SKY DROP (Downwell), NEON BREAKER (Breakout) and NEON PINBALL (a pinball tower).

The board boots to a **game-select menu**. Tap L/R to pick a game or the TILT card, then press OK. The highlighted game plays a demo behind the menu. Hold L+R to run the motion setup again. On results screens, OK retries and L/R returns to the menu. You can also quit to the menu from pause (hold L+R).

## NEON HOP

![hop](docs/hop.png)

Cross an endless neon city one hop at a time:

| Input | Action |
|---|---|
| **OK** (or flick the top toward you) | Hop forward |
| **L / R** (or a short tilt) | Hop sideways |
| **L + R** together (or flick the top away) | Hop back |
| **Hold OK** | Pause |

- **Traffic lanes:** bikes (fast, with light trails), cars and long trucks. A hit is a **SPLAT**.
- **Data streams:** ride the teal hover pads. They carry you sideways; drift off the edge and you're **SWEPT**, miss a pad and it's a **SPLASH**. Pads with a flashing red rim are about to sink.
- **Maglev rails:** when the signal flashes and the rails glow red, a train is about to scream through.
- **Plazas:** safe ground with neon blocks in the way and coins to grab (5 points each).
- **The glitch:** once you start, the floor dissolves from below and speeds up. It's never more than 5 rows behind your best row, and the bottom of the screen glows red as it closes in.
- **Score:** rows reached + 5 × coins. There's a milestone flash every 25 rows. Lanes get faster, denser and nastier as you go. Best score is saved.

## NEON STACK

Slabs slide in from alternating sides. **Any button, or a flick, drops one.** Whatever overhangs the tower is sliced off and tumbles away, so the slab gets narrower. Land within about 2 px for a **PERFECT** (+2), and three perfects in a row **grow the slab back**. The slabs speed up as you climb, and the sky shifts colour with height. Miss the tower and it's **TOPPLED**: the camera pulls back to show the whole tower. Hold L+R to pause.

## ORBIT

You circle a hexagon that pulses to a beat while walls close in from every side. Find the gap. **L/R or tilt** rotate you; walls block you sideways, and a wall in your lane ends the run. **Hold OK to slow time** while the focus bar at the bottom lasts (it refills slowly). The arena spins, flips direction and changes colour every level: POINT, LINE (10 s), TRIANGLE (20 s), SQUARE (30 s), PENTAGON (45 s), HEXAGON (60 s). Your score is the time survived. Hold L+R to pause.

## SKY DROP

Fall down an endless shaft in stark black, white and red. **L/R or tilt** steer. **OK jumps** on the ground. **In the air, OK fires your gunboots** downward (hold to keep firing): each shot slows your fall, breaks grey blocks (marked ones hold gems) and kills enemies. You get 8 shots, shown by the red pips on the right, and they refill when you land **or stomp an enemy**. White blobs and bats can be stomped; red spiked shells can only be shot. Kills without touching the ground build a **combo**, and landing on a combo of 3+ pays bonus gems. You have 4 hearts. Score is depth in metres plus gems. A flick also jumps or fires. Hold L+R to pause.

## NEON PINBALL

![pinball](docs/pinball.png)

Climb an endless pinball tower. Every floor is a table with flippers, slingshots, pop bumpers and rollover lights. The exit holes in a floor's ceiling line up with the drain of the floor above, so knock the ball up through a hole and it shoots up between the next floor's flippers. Drain off a floor and you fall back to the floor below. **Every 5th floor is a checkpoint:** draining off it costs a ball (its drain glows red). You get an extra ball every 10 floors. Floors get wider as you climb (the camera pans), and later the tower **branches** into twin chambers, each with its own flippers and exit, before merging again.

| Input | Action |
|---|---|
| **L / R** | Left / right flippers (all of them on that side). Holding both traps the ball. |
| **Hold OK, release** | Launch: the longer you hold, the harder the launch. |
| **OK** in play | **Boost**: spend a charge to fire the ball onward in whatever direction it's moving |
| **Flick** | Nudge the table. More than 3 nudges in 6 s is a **TILT**: flippers die for 3 s. |
| **Hold OK** | Pause (L+R is a flipper trap here, not pause) |

Passing up through an exit hole runs through a **lift ring** that carries the ball clear of the next floor's flippers. The flippers only block from above, so a rising ball slips between them. After you enter a floor (and after each launch) a **ball saver** gate glows across its drain for 4 seconds. Gravity starts light and reaches full weight around floor 15.

Boost charges (up to 3, shown bottom-left) come from lighting all three rollover lights, every 12 bumper hits, and each checkpoint. You start with one.

## NEON BREAKER

![arcade](docs/arcade.png)

Breakout, turned up. **L/R or tilt** slide the paddle; where the ball hits the paddle sets its angle, and paddle motion adds spin. **OK launches** the ball. **Press OK or flick just as the ball reaches the paddle to SMASH:** it returns faster and pierces straight through bricks (even steel) for a moment.

- Bricks: normal, **tough** (white outline, two hits), **steel** (grey, unbreakable except by a smash or a bomb), and blinking gold **bombs** that blow up their neighbours.
- Capsules fall from broken bricks: **W** wide paddle, **M** multiball, **L** lasers (OK fires), **S** slow ball, **+** extra life.
- Breaking bricks without touching the paddle builds a **combo** multiplier. Each cleared level brings a new layout, more tough bricks and a faster ball. You have 3 lives. Hold L+R to pause.

## NEON RUN

A race against the clock. You start with 40 seconds, and gathering things is how you stay alive.

![after](docs/after.png)
*v3: motion setup, gathering lines and gems, timer, magnet*

## Motion controls

On first boot the board walks you through a short **MOTION SETUP**:

1. **HOLD**: hold the board the way you'll play it.
2. **TILT >**: roll it to the right, then back to level.
3. **FLICK!**: tip the top edge toward you, quickly.

After that, **tilt steers** (proportionally, about 23° for full lock) and a **flick hops**. A flick in the air rolls. The setup works out which way the board is mounted, so any grip works. To redo it, hold **L+R** on the menu. On the menu's TILT card, tap OK to turn tilt on or off, and **hold OK to flip the steering direction** if tilting right moves you left. The buttons always work alongside tilt.

## Buttons

| Input | Action |
|---|---|
| **L / R** (hold) | Steer |
| **L + R** together | Boost (uses the energy bar) |
| **OK** on the ground / in the air | Hop / barrel roll (tap again to chain rolls) |
| **Double-tap L or R** | Dash: a sidestep that phases through walls (10 energy) |
| **Hold OK** (about 1 s) | Pause. OK resumes; hold L+R to quit. |

## What to gather

- **Gold orbs**: +0.1 s each (a little less later on), plus points. Every 5 in a row raises the multiplier (up to ×8). **Every 20 in a row: +2 s.** Missing an orb breaks the chain.
- **Pink orbs** float in the air over ramps and hop barriers: +0.25 s.
- **Cyan gems**: +2 s and 250 × multiplier points. Some sit just behind a wall.
- **Magnet** (red/pink horseshoe): for 10 s, every pickup within reach curves in toward you, airborne ones too.
- **Checkpoint arches** (gold, chequered) appear about every 10 s: +6 s, dropping to +3 s later on.
- **Ramps** launch you. Land a complete roll for big points; landing mid-roll is a **WIPEOUT**.
- **Barriers** are rarer now, and none appear in the first ~15 s. Hitting one costs 3 s and your combo, but never ends the run.

The clock runs up to 50% faster as the run goes on. The run ends at **TIME UP**, and your best score is saved to flash.

The RGB LED flashes yellow on orbs, cyan on gems, magenta on the magnet, gold at checkpoints and red on hits. It pulses red when you have under 10 s left.

## Build and flash

PlatformIO, from this folder:

```bash
pio run -t upload
```

- One build handles the kinds of screen the board is sold with. If yours isn't recognized, the first start shows test cards to choose from; hold the right button while plugging in to choose again.
- PlatformIO finds the board by itself. With several boards plugged in, add `--upload-port`.
- TFT_eSPI comes from the Wemos fork, pinned by commit and configured entirely through `build_flags`. No editing of library files is needed.

Serial at 115200 prints a boot banner and a `[stats]` line every 5 s (fps, render ms, push ms). Commands:

- `a`/`d` steer (menu: move, hop: sideways), `s` hop back, `b` boost, `w` OK, `p` pause, `r` back to menu
- `k` motion setup (from the menu), `v` flip steering direction
- `i` status, `Z` clear best score

### Desktop preview

The game logic and renderer have no hardware dependencies, so the same code runs on the Mac:

```bash
c++ -std=c++17 -O2 host/sim.cpp -o /tmp/neonrun-sim && /tmp/neonrun-sim /tmp
```

This writes PPM frames from a scripted run.

## Layout

- `src/gfx.h`: 128×128 RGB565 canvas. Spans, triangles, additive glow, blending, and the 5×7 font.
- `src/menu.h`: the console's game-select menu.
- `src/arcade.h`: shared input snapshot, effects kit and pause/results screens for the newer games.
- `src/game.h`, `src/render.h`: NEON RUN.
- `src/hop_game.h`, `src/hop_render.h`: NEON HOP.
- `src/stack.h`, `src/orbit.h`, `src/drop.h`, `src/breaker.h`, `src/pinball.h`: NEON STACK, ORBIT, SKY DROP, NEON BREAKER, NEON PINBALL.
- `src/main.cpp`: display, debounced buttons, QMI8658 driver and motion setup, LED, NVS storage, serial, app switching, frame pacing.
- `host/sim.cpp`, `host/hopsim.cpp`, `host/arcadesim.cpp`: desktop harnesses that run the real game code and write screenshots.

# NEON SPACE

Four space games for the **LOLIN S3 Mini Pro** (128x128 screen, three buttons, RGB LED), built on the Neon Arcade engine. Best scores are saved.

**Menu:** L/R pick a game (its demo plays behind the card), OK to start. **In any game:** hold L+R for one second to pause; in pause, OK resumes and holding L+R again quits. **Results:** OK retries, L/R returns to the menu.

| Game | Controls | Goal |
|---|---|---|
| **LUNAR LANDER** | L/R tilt (let go to level out), hold OK for thrust | Land on a lit pad while the speed readouts are green. The dotted line shows where you'll come down. Pads pay x1, x2 or x4; soft landings pay extra. Fly into F cells for fuel. Moon, Mars, Europa, Titan, with gravity rising. Three ships. |
| **STAR BATTLE** | L/R fly, guns fire themselves, OK fires homing missiles when the meter is full | Clear the waves. Pick-ups: G guns, S shield, M missiles. Not getting hit builds a multiplier up to x5. Every fourth wave is a mothership: destroy both turrets to open the core. |
| **MOON BUGGY** | L/R steer, hold OK to boost | Two-lap races against five rivals; the top three advance. Energy cells refill the boost. Ramps fly you over trouble, craters and rocks cost speed. |
| **STAR HOPPER** | L/R run, OK jumps (hold for higher), OK again in the air for the jetpack | Reach the rocket. Stomp aliens (chains pay more), collect crystals, touch the beacon to save your place. Four hearts, plus one per level. Levels are shuffled from hand-made pieces. |

## Build

```
pio run -e st7789 -t upload
host/build.sh [lander|battle|buggy|hopper|menu]      # Mac screenshots in host/out
host/sim stats [game]                                # autopilot and casual-player results
```

Serial (115200): `1`-`4` start a game, `a`/`d` tap L/R, `A`/`D` hold them, `w` OK, `W` hold OK, `q` pause/quit, `i` info.

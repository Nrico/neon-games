# NEON MIAMI

Six Miami mini games for the **LOLIN S3 Mini Pro** (128×128 screen, three buttons, RGB LED), built on the Neon Arcade engine. Each game ends in **WASTED** (the screen goes grey) or a results card, and cash is the score. Best scores are saved.

**Menu:** L/R pick a game (its demo plays behind the card), OK to start. **In any game:** hold L+R for one second to pause; in pause, OK resumes and holding L+R again quits. **Results:** OK retries, L/R returns to the menu.

| Game | Controls | Goal |
|---|---|---|
| **OCEAN DRIVE** | L/R steer, OK shoots | Cruise the beach boulevard. Hitting people or shooting anything earns wanted stars and the cops chase you. The LED strobes red/blue, and at 3+ stars there are roadblocks. Cops that crash into traffic are out. Stay out of sight to lose stars (bonus cash when you're clear). Health to zero: WASTED. |
| **DIRT BIKE** | R gas, L brake, OK hop; in the air press L/R to rotate, let go to self-level | Jump ramps and canals. The camera pulls back on jumps and a marker shows your landing: white good, orange rough (you lose speed), red WASTED (upside down, or water). Gas held from the ground doesn't rotate the bike. Flips pay cash and 3 s. Checkpoints add 9 s, shrinking to 3 s. |
| **SPEEDBOAT** | L/R steer, **OK toggles forward / reverse** | Pick up the floating package (the yellow arrow points to it), then run it to the marina (green arrow). Police boats chase you while you're carrying. Each delivery adds time. |
| **FAN BOAT** | L/R turn (it slides), hold OK to rev the fan (meter) | Run up a swamp channel at dusk. Gators bite, stumps and mangroves hurt, sawgrass slows you down. Three hearts, and you get one back every 250 m. |
| **JET SKI** | L/R carve, OK hops | Pass between the buoys for cash and time; a miss costs 3 s. Hit a ramp and tap OK in the air to spin, but finish the spin before you land. Dodge the yachts. |
| **BIG CATCH** | Hold OK and release to cast; L/R drift the lure; OK sets the hook; hold OK to reel | Fish until sunset (100 s). Let go of OK when the line meter goes red or it snaps. A shark will go after a fish you're fighting. |

## Build

```
pio run -e st7789 -t upload
host/build.sh [drive|dirt|boat|fan|jet|fish|menu]   # Mac screenshots in host/out
```

Serial (115200): `1`–`6` start a game, `a`/`d` tap L/R, `A`/`D` hold them, `w` OK, `W` hold OK, `q` pause/quit, `i` info. Stats print every 5 s (fps, render time, temperature). The CPU runs at 160 MHz.

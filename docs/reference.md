# VT Imp Dial reference manual and release notes

This is the full manual for the dial firmware, with the release notes for every build. For the short version, see the [README](../README.md) and the [illustrated guide](https://herovello.github.io/VT-Imp-Dial/guide/). **Settings → Firmware version** shows the installed release (**V1.1**). The firmware installs over USB, from the [web installer](https://herovello.github.io/VT-Imp-Dial/install/) or the Mac script below. The trainer connects over Bluetooth. Wi-Fi is never used.

## What changed in V1.1

V1.1 adds your own LED colors and a Screen rotation setting, makes rep counts and rep vibration clearer, renames three Fiendish Theme modes, replaces the battery percentage with bars, and fixes a cut-off label and a flash at power-on. Settings saved by V1 carry over, and the speaker chip does not need updating.

1. **New Fiendish Theme names.** With **Settings → Fiendish Theme** on, Old School is now **Ironforged** (was Iron), TUT is **Chainbound** (was Chained Up) and Echo is **Retribution** (was Sync). Balor Mode, Descent and Fury keep their names, and so do the usual names with the theme off. Only the names change: your selected mode, saved settings and training are the same.
2. **Screen rotation.** **Settings → Screen rotation** (0 to 345 degrees, in 15 degree steps) turns the picture so you can mount the dial with the cable pointing any way. Turn the ring until it reads upright, then tap **Apply**. Taps and swipes turn with the picture, and the ring keeps its direction.
3. **Echo shortcut.** The **Eccentric** label in the mode shortcut now shows in full instead of losing its last letter.
4. **New battery picture.** The battery shows one to four slanted bars instead of a percentage: four at about 80% and up, three from 55%, two from 30%, one yellow bar from 10%, and a red outline below that. A percentage worked out from voltage looked more exact than it was, and could stop at 89% on a full battery. On USB power the battery shows **USB** and a yellow bolt the whole time it is plugged in, because the dial cannot read the battery over USB or tell charging from full. Unplug it to see the bars.
5. **No flash at power-on.** The backlight now stays off until the first picture is ready, then comes up with the landing animation. Before, it came on as soon as the screen was cleared, which could flash what the panel held at power-on.
6. **New LED colors.** **Settings → LED color** adds **RGB**, which steps the trainer's lights through seven colors while no set is running, like Phoenix's hidden Disco Mode. With Fiendish Theme on, RGB is called **Tiamat**. **Blue** is now a deep navy shade.
7. **Your own LED color.** **Custom**, at the end of the LED color list, makes a color on the dial. Choose **Steady** for one color or **Rotating** for three that the trainer steps through, turn around the rainbow ring to pick each color, then pick its shade.
8. **Clearer rep counts.** The ring no longer lights up all the way round for half a second when a rep counts. It keeps following your cables, and the number is the signal. The number also changes only once: it appears in white as you reach the top, instead of grey first and white when the trainer counts it. If the trainer doesn't count the rep, it drops back. The TUT target cue also leaves the ring alone; it shows its message and buzzes. Your **Rep reminder** still lights the ring once.
9. **Quicker rep vibration.** **Rep beats** is now a short tap at the top of the rep, as the number appears, instead of a three-quarter-second buzz when the trainer counts it near the bottom. On fast reps the old buzz ran into the next rep. If the trainer then doesn't count that rep, you will have felt a tap for it. The long buzz is kept for the slowing-down warning.

### First check for V1.1

1. Install and confirm **V1.1** under **Settings → Firmware version**.
2. Turn **Settings → Fiendish Theme** on and check **Ironforged**, **Chainbound** and **Retribution** on the picker and on Ready, with **Mode shortcut** on.
3. Try each **Settings → Screen rotation** setting: the picture fills the screen, and **Back** and **Apply** respond where they are drawn.
4. Check the battery shows bars when unplugged, and **USB** with a bolt when plugged in.
5. Turn the dial off and on: the screen stays dark, then the landing animation fades in without a flash.
6. Do a light set: the number counts each rep and the ring only follows your cables. With **Rep beats** on, one short tap comes with each number.

<details><summary>What changed in V1</summary>

V1 is the first public release. It is RC36 plus an optional Fiendish Theme with Balor artwork, a landing screen, rep counts on the beat and a Speaker Bluetooth switch and a USB charging indicator. Rep counting, set start and stop, resistance and Bluetooth timing are unchanged. Settings saved by RC36 carry over.

1. **Fiendish Theme.** **Settings → Fiendish Theme** (On/Off, starts Off) renames the modes everywhere they appear: Old School → **Iron**, TUT → **Chained Up**, TUT Beast Mode → **Balor Mode**, Echo → **Sync**, Eccentric Only → **Descent**, Pump → **Fury**, and turns on the Balor artwork below. Off keeps the usual names with no Balor art. Only names and art change: mode IDs, picker order, visibility switches, saved Per rep values and trainer setup are the same either way. Set reports and history keep the name that was showing when they were written. Two-word names too wide for the Mode shortcut cell (TUT Beast Mode, Chained Up, Balor Mode) stack on two lines.
2. **Balor Mode picker (theme on).** When the picker is on Balor Mode, the Balor poster fills the face: wings spread across the top, white mane near the rim, fists above the large **Balor Mode** title, then **Back** and **Apply**. Connection and battery move to one small footer below the buttons (tap it for Bluetooth). Turning to another mode brings back its usual picker.
3. **Balor head emblem (theme on).** On Ready and during sets the Balor head sits beside Balor Mode, tinted with your LED colour (brought up to full screen brightness so it stays readable). With LED colour **None** it is white. With **Mode shortcut** (Training Variations) on, the mode stays at left and **Per rep** at right: editable on Ready, read-only during a set. With it off, head and name are centred and the small **Per rep** shortcut stays at the bottom. The emblem sits above the rep numbers and is not redrawn by reps or live load.
4. **Landing screen.** At power-on the dial plays the 2-second Imp Dial animation (fade in, two lightning flashes, a shine across the title, a wink, the moving floor grid) while Bluetooth starts. It then holds until the trainer connects, 3 seconds at most. A tap or a knob turn skips it, and that tap or turn does nothing else. If a stop was left pending by a reset during a set, the dial skips the animation. **Settings → Landing screen** (On/Off, starts On) turns it off.
5. **Rep counter on the beat.** The speaker beep or spoken count now plays at the top of each working rep, when the grey number appears, instead of when the trainer confirms the rep near the bottom. If a rep is not counted, the next top repeats that number. AirPods still add their own Bluetooth delay of roughly a fifth of a second.
6. **Speaker Bluetooth switch.** **Settings → Speaker Bluetooth** (On/Off, starts On). Off turns the speaker chip's Bluetooth off, so it stops searching for and reconnecting to your speaker or AirPods, but keeps the pairing; On reconnects without pairing again. **Pair** also turns it On.
7. **USB charging indicator.** On USB power the battery icon shows **USB** for 2 seconds, then a yellow bolt with the battery percentage for 2 seconds, and repeats (on the Balor Mode picker footer: **USB**, then **Charging 82%**). Only the battery icon is redrawn, so reps and sets are not disturbed. The knob can only tell that USB power is present: its battery reading stops working while USB is plugged in, and it cannot tell charging from full. So the percentage is the last reading taken before you plugged in (shown as 100 without % when full), and the bolt alone shows if it booted on USB.
8. **Speaker chip version 3.** Speaker Bluetooth Off needs the updated speaker chip. Reinstall it once with `bash speaker-chip/install-speaker-chip.sh` (flip the USB-C plug at the knob, as before). Until then, the Speaker page says **Reinstall the speaker chip to turn it off**, and everything else works as in RC36.

The animation adds about 334 KB and the Balor art about 56 KB to the firmware (1.94 MB of the 3.1 MB app space).

**First check for V1**

1. Install and confirm **V1** under **Settings → Firmware version**. The landing animation plays on the restart after the install.
2. Open the mode picker and turn to TUT Beast Mode, then past it both ways. It should look like every other mode.
3. Turn **Settings → Fiendish Theme** on. Check the new names on the picker, Ready and the set summary, and the Balor poster on the picker (tap Back, Apply and the footer).
4. On Ready with the theme on, try two LED colours and **None**, and **Mode shortcut** on and off.
5. Do a light Balor Mode set and watch the head stay put through the warmups and the first working reps.
6. Turn **Settings → Landing screen** off, power-cycle, and check it goes straight to Home.
7. Unplug USB for a minute, then plug it back in and check the battery alternates between **USB** and the bolt with your percentage.

</details>

<details><summary>What changed in RC36</summary>

1. **Rep counter on a speaker or AirPods.** **Training → Rep counter** is one dial: **Off**, **Beeps**, **Male voice** or **Female voice**. Warm-up reps always get a soft beep. Working reps get a neutral beep, or the count spoken (1 to 50; above 50 it beeps). The voices are Kokoro "Michael" and "Heart" (open source, Apache 2.0), stored on the speaker chip. All other RC35 tones (start, end, slow, rest, stop, target) are gone.
2. **Speaker page.** **Settings → Speaker** shows the speaker status, **Volume** (turn the dial; AirPods have no volume buttons), **Pair** (forgets the old speaker and searches for 60 seconds) and **Disconnect** (drops and forgets it; the speaker chip stays off until the next Pair). If the speaker drops out, the chip keeps trying to reconnect every 20 seconds.
3. **Two-word set commands.** **Start set**, **Stop set** and **End set**. Stop set and End set work as a spoken emergency stop when Voice stop is on. The single words still work. Every clock command already had a two-word form.
4. **Wi-Fi removed.** The Wi-Fi setup, update check and Check for update button are gone. The radio is never turned on. Updates stay by USB.
5. **Speaker installer fixed.** `speaker-chip/install-speaker-chip.sh` installs the ESP32 board tools if they are missing and uploads at the slower speed that works on this knob.

**First check for RC36**

1. Install and confirm **RC36** under **Settings → Firmware version**.
2. Reinstall the speaker chip (below). Until you do, **Settings → Speaker** says **Reinstall the speaker chip**.
3. **Settings → Speaker → Pair**, then open the AirPods case and hold its button until the light flashes white. Wait up to a minute.
4. Set **Training → Rep counter** to a voice and do a light set: warm-ups beep, working reps are counted aloud.
5. With Voice stop on, try **stop set** during a light set.

## Speaker chip (optional)

1. Run `bash speaker-chip/install-speaker-chip.sh` in Terminal from this folder. It downloads the ESP32-A2DP library from GitHub (fixed version), builds the speaker sketch with both voices, and asks you to **flip the USB-C plug at the knob** so the Mac sees the second chip (`cu.usbserial`). Flip it back afterwards.
2. On the dial: **Settings → Speaker → Pair**, then put the speaker or AirPods in pairing mode.
3. Choose **Training → Rep counter**.

The speaker chip writes what it is doing to its USB port (115200 baud), which helps if pairing fails.

</details>

<details><summary>What changed in RC35</summary>

1. **Clock pages are smooth again.** RC34 lowered the dial's screen priority on the Timer and Stopwatch pages to help voice, which made swipes and some Stopwatch digits lag. That change is undone. The two-word voice commands stay, since they were what made voice better.
2. **Settings tidy-up.** **Training Variations** is now **Mode shortcut**. **Weight gauge** is now **Weight ticks** (On/Off). **Stall** is now **Stall stop**. Dial hints all read **Off below 1**. The old Rest page is gone for good. Defaults stay: Set summary 1:30, Start countdown Off, Speed auto-end On, Stop at top Off, Rep beats On.
3. **Timer favorites** moved from Settings into the **Training → Timer & stopwatch** editor, as a third row: **Shown on Timer** or **Hidden**.
4. **Ends at rep N.** With Stop at top on, the set screen shows **Reps · ends at rep N** under the rep number (not in Echo or Eccentric Only).
5. **Set lock.** From pickup until the set ends, the dial ignores knob turns, the back swipe and stray taps, so a bump can no longer change the weight and stop your set. **End set**, the double tap and voice **stop** still work.
6. **Double-tap emergency stop.** During a set, tap the screen twice quickly anywhere. It sends the normal stop and buzzes once. It does not depend on hitting the End set button.
7. **One cable, automatically.** If you only use one side, the dial notices within a rep or two and follows that cable alone for range, tick and speed. The left/right bars hide. Pick up the other side and it goes back to both. There is no setting.
8. **Fault labels and temperatures.** **Settings → Machine diagnostics** now names each fault word (the same decoding Phoenix uses) and shows the trainer's temperature readings.
9. **Wi-Fi updates.** **Settings → Firmware version** shows the saved Wi-Fi network and a **Check for update** button. It downloads the newest release from your GitHub repo and installs it. If the new build doesn't make it through its first 60 seconds, the dial rolls back to the previous one by itself. Updates only run with the trainer idle.
10. **Speaker or AirPods cues (optional hardware step).** The knob's second chip can send short tones to a Bluetooth speaker or AirPods: rep, rep target, set start, set end, speed loss, rest finished and stop. These are our own tones. This needs a one-time flash of the second chip (below). Without it, **Settings → Pair speaker** says **Speaker chip not installed** and nothing else changes.

**First check for RC35**

1. Install and confirm **RC35** under **Settings → Firmware version**.
2. Swipe between Timer and Stopwatch and watch the Stopwatch digits. They should be as smooth as RC33.
3. During a light set, turn the knob and swipe back. Nothing should change. Then double tap to stop.
4. Do a few reps on one side only and check the ring follows that side.
5. Turn on Stop at top with a low target and check the **ends at rep** line.

RC35's Wi-Fi updates and speaker tones were removed in RC36.

</details>

<details><summary>What changed in RC34</summary>

RC34 is RC33 made fast again, plus Phoenix-style speed loss, Stop at top, simpler settings and better clock voice.

1. **Set screen speed is back.** RC33 slowed the rep number to about 150 ms (RC32: about 10 ms). The ring was redrawn in 72 boxes on every rep, the tick and the flash each repainted the whole ring, and the range arc and bars added 10 extra frames a second. RC34 looks up every rim pixel in a table built once, redraws only the ring pixels that change, moves the tick by repainting just its old and new spot, updates the arc and bars together with the load line (at most 5 times a second, and only when they visibly move), and starts the rep flash on the frame after the new number. In bench tests the rep frame now costs about the same as RC32's.
2. **Speed loss, as Phoenix measures it.** Each counted rep's average lifting speed is compared with the first rep at full weight (ramp-up reps never count as the reference). At **20%** slower the ring turns red and the dial buzzes once. RC33 used 35% against peak speed, so the 10% drop in your 5 lb set never triggered.
3. **Speed auto-end (on by default).** Two counted reps in a row at 20% or more end the set with the normal stop, as in Phoenix. Turn it off in **Training → Speed auto-end**; you still get the red ring and one buzz.
4. **Stop at top.** **Training → Stop at top** is one dial: Off, or a rep target from 1 to 99. When that rep's number appears at the top, the dial counts it and sends the normal stop, so the weight releases at the top instead of after lowering. If Speed auto-end ends a set while Stop at top is on, the rep showing at the top is counted too. The trainer stays in unlimited reps. It does nothing in Echo and Eccentric Only. **Try it first at a light weight from full extension** before relying on it.
5. **The tick locks to the trainer.** The trainer flags the moment a rep has gone high enough to count (the top-ready signal). The white tick now sits at the median height of the last three reps where that flag appeared. The report shows that height and how many reps had it.
6. **Timer ring.** The circling light is gone. The lit part is your LED colour, and the unlit track is the same colour at about 20% instead of charcoal. The set-screen ring and rest ring use the same colours (amber for a short rep, red for speed loss).
7. **Stopwatch ring.** The Stopwatch ring fills once a minute, starting at 12 o'clock, in the same colours.
8. **Settings are single dials.** **Set summary** goes Off, then 0:15 to 10:00. That time is also the rest countdown on the summary page. **Start countdown** goes Off, then 1 to 10 seconds. **Rest timer** is gone. If your saved rest was longer than your summary time, RC34 uses the rest time.
9. **Clock voice.** RC31 put the screen ahead of the speech detector, and the clock pages redraw 8 times a second, so the detector fell behind and missed words. On a listening clock page the detector now goes first. Two-word commands were added because the speech model hears them much more reliably than one-syllable words: **start timer**, **stop timer**, **pause timer**, **resume timer**, **reset timer**, **repeat timer**, the same five with **stopwatch**, **start clock**, **stop clock**, **lap time** and **next lap**. The single words still work.
10. **Report.** Each set adds the reference rep and its speed, the last speed, the current and worst loss, whether it ended on two slow reps, and the top-ready height. Two new end reasons: **Stop at top** and **Speed auto-end**. The history format changed again, so RC34 starts a new history.

**First check for RC34**

1. Install and confirm **RC34** under **Settings → Firmware version**.
2. Do a light set and run **Save Dial Report.command**. Check **Rep to screen** and **Frame** in the speed line (target: close to RC32's 10/23 ms).
3. Look at where the tick sits and the **Trainer top-ready** line in the report.
4. On the Timer and Stopwatch pages with Clock voice on, try both single words and the two-word commands from a normal distance.
5. Try **Stop at top** with a low target at a light weight.

</details>

<details><summary>What changed in RC33</summary>

RC33 is RC32 plus new set screens. Rep counting, starting, stopping and Bluetooth timing are unchanged. The trainer still decides which reps count; the dial only shows you why.

1. **Range of motion on the set screen.** During a set, the outer ring follows your cable position. The warmup reps teach it your full range, which fills about 300 degrees of the ring. A small white tick marks where the trainer counts the top of a rep. If you turn back before the trainer counts the rep, the ring turns amber and the caption reads **not counted: go higher** for 2 seconds. The tick adjusts itself as reps are counted or missed.
2. **Loading.** While the trainer is still ramping up to your weight during working reps, the live load line (for example **32.0 / 50 lb**) is yellow. It turns white once the weaker cable reaches the full weight.
3. **Slowing.** The dial remembers how fast your first three working reps moved. When a later rep is 35% slower or more, the ring turns red and the caption reads **slowing: near failure**.
4. **Left/right bars.** Two thin bars beside the rep number show each cable's live force against your weight. They only appear when both cables are in use.
5. **Rep flash.** The rim pulses in your LED colour for half a second when a working rep is confirmed, at the moment the grey number turns white. It follows the Rep beats rules: no warmups, and one pulse if several reps arrive together.
6. **Timer light.** A light circles the Timer ring once a second while it runs, on top of the shrinking ring from RC32.
7. **Set Summary and Rest are one page.** It shows mode and weight, rest time left (**Rest 1:00**), working reps and any short reps (**+2 not counted (short)**), one row with average range, left/right split and speed drop (orange only if 25% or more), and **Full weight by rep N** or **Never reached full weight**. TUT and Echo results stay. The rest countdown runs around the rim. Turn the dial to add or remove 15 seconds. At zero, the rim pulses for 2 seconds and the dial buzzes.
8. **Bluetooth signal.** The dial measures signal strength every second. **Save Dial Report** and **Watch Dial Speed** show the average, worst and best, and each set in the history keeps its average and worst. Wi-Fi is never started.
9. **LED colours** are now written into the dial (same names, values and order). The installer no longer downloads anything from Project Phoenix.
10. **Two more 750 ms limits relaxed.** After a stop, one late reading no longer restarts the settle check (now 1.5 s). A spoken **Start** survives one late reading (now 1.5 s).
11. **Report.** Each set in the history also shows average range, short reps, left share, speed drop, when it reached full weight, the learned rep range and the trainer's own range values. The history format changed, so RC33 starts a new history.

#### First check for RC33

1. Install and confirm **RC33** under **Settings → Firmware version**.
2. Do a light set. Watch the ring follow the cable. Try one deliberately short rep and look for the amber ring and caption.
3. After the set, check the merged Summary page and the rest countdown on the rim.
4. Run **Save Dial Report.command** and send the file. The new **Signal** line and the **Learned rep range** line tell me whether the tick sits where the trainer really counts.

</details>

<details><summary>What changed in RC32</summary>

RC32 is RC31 plus a new report, a pulley fix, a Timer ring and one default change. Set counting, Bluetooth speed and the screen work exactly as in RC31.

1. **Dial report.** Double-click **Save Dial Report.command**. It finds the dial's own USB port by itself and never uses the knob's second chip (`cu.usbserial`), which is what made the RC31 report fail. If it only sees that chip, it waits up to 30 seconds and asks you to turn the USB-C plug over. The report is saved to **Downloads** as `V-T-Imp-Dial_Report_*.txt`. The old **Save Last Set Report.command** now runs the new one.
2. **The report now shows:**
   - **Recent sets.** The last 10 sets, each with mode, weight, start method and countdown, warmup and working reps, how often the grey pending rep showed, why the set ended, and how the dial decided the cables were free again. A timeline after pickup shows start sent, start accepted, first warmup, first working rep, last rep, set end, stop accepted and ready for the next set. It also shows start height, position and cable force at start, the resting force before the set, the force after the stop and the limit it was checked against, and the speed figures from RC31.
   - **Stuck screens.** The last 6 times a waiting message (such as **Waiting for tension to settle**) stayed up for 10 seconds or more. For each one, the report shows the cable forces, the limit they had to get under, the learned resting force, positions and how long the message stayed up.
   - **Live check.** What the dial is waiting on right now and the numbers behind it.
   The history is written only between sets, never during one.
3. **Watch Dial Speed.command** uses the same port finder. Its live log now adds the **Live check** after each speed block.
4. **Pulley, bar and retractor setups.** RC31 compared cable force after a stop against a fixed bare-deck force (about 2.75 kg). A bar, pulley or retractor on the cables keeps them above that, so the dial stayed on **Waiting for tension to settle**. RC32 learns the steady force where your cables actually rest while idle, and after a stop accepts anything up to 1 kg above it. If no resting force is known yet, three seconds of still cables at an unchanging force under 15 kg counts as settled. A trainer that is still loaded at your set weight still fails the check. The same learned force is used for **Waiting for resting cable tension** before a start.
5. **Timer ring.** The Timer's outer ring counts down: full when set, shrinking clockwise 8 times a second while running, empty when finished. Only the changed sliver of the ring is redrawn. Stopwatch is unchanged.
6. **Start countdown is Off by default** on a new or reset dial. Your saved setting is kept. You can still turn it on in **Settings → Start countdown**.

#### First check for RC32

1. Install, confirm **RC32** under **Settings → Firmware version**.
2. Start the Timer and watch the ring shrink. Turn the Timer dial while stopped; it should still feel like RC31.
3. Try the pulley movement. Leave the bar hanging still for a couple of seconds before you start, so the dial learns its resting force.
4. Afterwards, double-click **Save Dial Report.command** and send the file from **Downloads**.

</details>

<details><summary>What changed in RC31</summary>

RC31 is RC30 plus four behaviour changes taken from Project Phoenix and one display change. Everything else, including the stop handshake, deck clearance, set reports and the Bluetooth check, is unchanged.

1. **Faster cable readings.** RC30 waited 80 ms after every reading on a 50 ms Bluetooth connection, so it saw the cables about 5 times a second. RC31 reads again as soon as the last reading returns whenever Home is showing or a set is running, the way Phoenix does. It asks the trainer for an 11.25 to 15 ms connection (what Phoenix asks Android for) and transmits at +20 dBm instead of +9 dBm. Flash saves wait until a set ends.
2. **A late reading no longer ends a set.** RC30 stopped when two fresh readings were more than 750 ms apart. RC31 keeps the set going through a gap, shows **Weak Bluetooth signal** after 3 seconds without a reading, and stops only after 5 failed reads spanning 7.5 seconds (Phoenix's limit) or a disconnect.
3. **Pickup keeps your start height.** Once the dial has learned where your handles rest (deck, rack or shoulder height), a change in cable tension while you lift no longer sends it back to **Learning start height**, and neither does a late reading under 5 seconds. Tension is still checked before the start command: the final quiet hold before resistance requires resting tension, as before. Voice start keeps RC30's rules.
4. **Reps show at the top of the movement.** When the trainer reports the top of a working rep, Home shows the next number in grey straight away. It turns white when the trainer confirms the rep. Phoenix does the same. Warmups are unchanged. Vibration still fires on the confirmed rep.
5. **Screen.** The voice recognizer used to outrank the screen on the same processor core, so the screen and dial waited while it listened (sets, Stopwatch, Timer). RC31 gives the screen priority and moves the Bluetooth worker to the other core. Home now sends only changed pixels during a set too, in one burst after the frame is composed, so a new number appears at once. The live load updates 10 times a second.

#### Speed log

- **Save Last Set Report.command** now ends with a **Speed** section for the latest set: Bluetooth reads per second, read times, the longest gap between fresh readings, gaps ridden out, rep-to-screen time, the longest UI stall, frame times per screen, and the connection interval and RSSI.
- **Watch Dial Speed.command** prints the same figures live once a second while the dial is plugged into the Mac. Use the dial normally, then press Control-C. The log is saved in **Downloads**.

#### First check (trainer off is fine for the screen)

1. Install, confirm **RC31** under **Settings → Firmware version**.
2. Double-click **Watch Dial Speed.command**. Swipe to Stopwatch and Timer, start the stopwatch, turn the Timer dial. Watch **Frame time** and **Longest UI stall**.
3. Turn the trainer on and connect. On Home, **Bluetooth reads** should be well above RC30's 5.5 per second, and **Connection interval** should read 11.25 to 15 ms. If it still reads 50 ms, the trainer refused the shorter interval.
4. Then do a light set. Afterwards run **Save Last Set Report.command** and send the output.

</details>

## Install or update from your Mac

Unzip the download in **Downloads** and connect the knob with its USB data cable. Close any serial monitor. If you use `screen`, press Control-A, release, press lowercase k, then y. Run this in Terminal:

```sh
/bin/bash "$HOME/Downloads/vt-imp-dial/install-on-mac.sh"
```

If you extracted the release somewhere else, this command lets you select the folder:

```sh
knob_folder=$(osascript -e 'POSIX path of (choose folder with prompt "Select the vt-imp-dial folder")') && /bin/bash "${knob_folder%/}/install-on-mac.sh"
```

Install between sets with both cables unloaded and resting. The LED colour presets are built into the sketch (`ready_led_colors.hpp`), so installing needs no internet access beyond the Arduino tools.

The profile uses ESP32 core 3.2.0, NimBLE-Arduino 2.5.0 and GFX Library for Arduino 1.7.0. Its 16 MB speech partition layout includes Espressif’s local English command model. The workout runs with voice off until you enable it.

After compiling, the installer checks the English speech model and its upload address against the compiled partition table. It also checks that the partition holding the saved settings and stop-recovery record is in its original location. It then detects the current native USB port. Keep the knob connected and unplug any other USB development boards while uploading. If several modem ports are present, the installer shows a port picker. On this Waveshare model, the orientation of the USB-C plug at the knob selects the processor. If the ESP32-S3 port does not appear, flip that plug and reconnect. If a build succeeded and only the upload failed, rerun `/bin/bash install-on-mac.sh --upload-only` from the same sketch folder to reuse the build. [Waveshare USB-C routing](https://www.waveshare.com/product/esp32-s3-knob-touch-lcd-1.8.htm)

## Check the Bluetooth connection

To investigate a **cable reading discontinuity**, you can run an unloaded check. It times Bluetooth cable readings with both handles on the deck. Leave them there for the entire check.

1. Start with the Trainer+ **off**. Extract the RC34 ZIP in **Downloads**, connect the knob to your Mac with its USB data cable, and close any serial monitor.
2. In Terminal, run the Bluetooth check from the extracted folder.

```bash
/bin/bash "$HOME/Downloads/vt-imp-dial/Run Bluetooth Check.command"
```

3. When prompted, turn on the trainer and connect from Home. Leave the knob in its **usual position** for the first 30-second reading.
4. At the next prompt, place the knob **beside the Trainer+**. Keep USB connected and move the Mac with the knob if needed. Press **Return** for the second 30-second reading.
5. Attach the new `V-T-Imp-Dial_Bluetooth_Check_*.txt` file from **Downloads** when reporting the result. Terminal prints its exact path.

## Navigate the dial

Home opens at **Ready**, with the middle of the three bottom dots lit. The right-edge dots show which clock pages are enabled.

| From idle Home | Page | Controls in dial order |
| --- | --- | --- |
| Swipe right | Training (left dot) | Mode shortcut, Rep beats, Rep counter, Rep reminder, Set summary, Speed auto-end, Stall stop, Start countdown, Stop at top, Timer & stopwatch, Training modes, TUT target cue, Voice control |
| Swipe left | Settings (right dot) | Bluetooth, Brightness, Firmware version, LED color, Machine diagnostics, Screen rotation, Screen sleep, Speaker, Vibration, Weight ticks, Weight turning, Weight units |

Turn the ring or swipe vertically to browse the three visible rows. Tap the highlighted row to open it or switch its value. From the list, swipe back toward Home. Tap the connection header on any main page to reach Bluetooth.

## Timer and stopwatch

To choose which clock pages appear, go to **Training → Timer & stopwatch**. Turn between **Timer** and **Stopwatch**, tap **Show** or **Hide** for the selected page, then tap **Back**. Each choice saves separately. You can hide both. The third row, **Timer favorites**, shows or hides the favorite buttons on Timer.

On Home and the clock pages, dots near the right edge mark the vertical pages. The bright dot marks your position. The visible dots follow the page order from top to bottom, with Stopwatch above Home and Timer below it. A hidden clock drops out of the stack. From Home, swipe **up** for Timer or **down** for Stopwatch. Swipe in the opposite direction to return. Both clocks keep time when you leave their pages. Hiding Timer silences its completion alert. Your favorites survive a restart. When you touch an available clock button or timer favorite, a short white underline appears inside it. A tap takes effect when you lift your finger. Drag away to cancel.

| Timer | Control |
| --- | --- |
| Choose a duration | Turn the ring before starting. Slow clicks change the duration by one second and brisk clicks by fifteen. The range is **0:01–99:59**, initially **1:30**. Tap **Start** to begin. |
| Use a favorite | Tap **0:30**, **1:00** or **1:30** under the large number to select it. Turn the ring to a new duration, then hold and release a favorite to save that duration in its place. |
| Pause or end early | **Pause** keeps the remaining time. **Resume** continues. **Stop** returns to the selected duration. |
| Repeat | At zero, the timer shows **0:00** and **Repeat**. With **Settings → Vibration** enabled, the dial gives two pulses. A trainer stall, fault or stop-recovery alert takes priority over the timer vibration. **Repeat** immediately runs the same duration again, including a custom time. |

The large stopwatch number shows total elapsed time. **Lap** records the time since Start or the preceding lap. **Stop** freezes the total. **Resume** continues the same stopwatch and **Reset** clears both the total and the entries. Three numbered splits fit below the total, newest first. Each shows minutes, seconds and hundredths. Turn counterclockwise to see earlier laps and clockwise to return to newer ones. The watch keeps timing while you browse. Marking another lap brings the newest entries back into view. Leaving or hiding the page preserves the list. Each stopwatch session holds up to 1,024 entries in memory. At capacity the dial shows **Lap full** and keeps the existing entries. Restarting the knob clears the stopwatch session. Both clock pages have a ring in your LED colour on a dim track of the same colour: the Timer ring shrinks as time runs out, and the Stopwatch ring fills once a minute. With **None** the ring is a light neutral.

Show at least one clock page. Turn on **Training → Voice control → Clock voice**, tap **Apply**, then reopen **Clock voice**. Say a word and look for **Heard** to check recognition. Show Timer to preview **Repeat** and Stopwatch to preview **Lap** or **Split**. On either clock, the title shows **Heard** and the word the dial recognized for about 1½ seconds. If the dial hears a command that cannot act in that state, the title still reports it. For a missed **Pause**, try **Freeze**. For a missed **Lap**, try **Split**. Returning Home restores the independent set voice controls.

| Clock state | Timer | Stopwatch |
| --- | --- | --- |
| Ready | **Start** begins the countdown. | **Start** begins timing. |
| Running | **Pause** or **Freeze** holds the remaining time. **Stop** returns to the full duration. | **Lap** or **Split** records a split. **Pause**, **Freeze** or **Stop** freezes the total. |
| Paused | **Resume** or **Start** continues. **Reset** or **Stop** restores the full duration. | **Resume** or **Start** continues. **Reset** clears the total and laps. |
| Timer finished | **Repeat** immediately starts the same duration. **Reset** returns to Ready. | — |

## Save a set report

During an active set, the dial can discard a single short or empty Bluetooth response and continue when fresh cable readings resume promptly. The dial permits one such retry per credited rep. Repeated bad readings, a lost connection or an expired cable-data timeout still stop the set. If it loses reliable readings and stops, Set Summary shows **Set interrupted** with the reason. With only Rest enabled, the reason appears beneath the timer. The saved report keeps the working reps already credited.

After an unexpected stop or a pickup that keeps returning to **Learning start height**, plug the dial into your Mac. You can leave the trainer off. Close any open serial monitor and double-click **Save Dial Report.command** in the extracted RC34 folder. It finds the dial’s USB port (`/dev/cu.usbmodem…`) by itself. Look for the new `V-T-Imp-Dial_Report_*.txt` file in **Downloads**. If needed, you can run the helper from Terminal.

```bash
/bin/bash "$HOME/Downloads/vt-imp-dial/Save Dial Report.command"
```

- **Pickup.** The export includes the latest recorded motion pickup transition and the latest pickup reset and its reason. These entries can explain a prompt change before a set starts. A later successful pickup can replace the latest transition while the earlier reset remains available. Read the pickup entries separately from any previous set.
- **Set.** The report keeps the latest set and the most recent interrupted set. It includes the start method, credited warmups and working reps, the stop trigger and acknowledgment, and whether the deck was required. For a cable-data interruption, RC30 can also show how the time since the last fresh reading was spent inside and outside Bluetooth monitor reads, how long the final read took, how far the trainer’s timestamp advanced, and how many readings repeated the previous timestamp. When an active set ends because of an invalid, timed-out or discontinuous cable reading, reports recorded on RC30 or later can show **Rep notifications during final cable read**. A positive count means valid trainer rep notifications reached the dial while that read was in progress. Zero leaves the cause of the delay open.
- **After a restart.** The dial saves pickup changes in batches while running on battery. Leave it powered when you reconnect if a prompt just changed. After a sudden power loss the most recent change can be missing. Reports created by RC27 keep their original set details. Pickup transitions and detailed read timings begin with RC28. Voice audio is never recorded.

## Calibration and the working display

RC30 requests three range-of-motion reps at the start of every set in Old School, TUT, TUT Beast, Echo, Pump and Eccentric Only. Earlier builds let you choose a shorter warmup. On the owner’s Trainer+, one rep led to an error in Echo and failed to load working resistance in TUT. Three worked in both. RC30 ignores the retired preference on upgrade.

Project Phoenix is the source for our Trainer+ integration. The fixed-weight and Echo start commands use different calibration fields. The knob requests three in both. [Phoenix activation packets](https://github.com/9thLevelSoftware/Project-Phoenix-MP/blob/86dff642/shared/src/commonMain/kotlin/com/devil/phoenixproject/util/BlePacketFactory.kt)

The colored weight gauge is available on the idle Home weight selector. During a set, the outer ring keeps the selected color and can still flash briefly for a cue or stall. Returning both handles to the deck runs the automatic stop timer without drawing a light around the rim. After calibration the dial holds **3/3** until the trainer credits **working rep 1**. Once the trainer acknowledges a normal stop, the dial opens your enabled post-set page or returns to Ready. Check that the working resistance has released before the next pickup.

To record a trace, open a new Terminal window **before picking up a handle**. Substitute the current USB port from the installer's “Uploading to” line if yours differs. This example creates a new folder in Downloads so each recording has its own log.

```bash
trace_folder=$(mktemp -d "$HOME/Downloads/Imp-trace.XXXXXX") && cd "$trace_folder" && screen -L /dev/cu.usbmodem1101 115200
```

The **Set start** line records the requested setup, the outgoing calibration fields, and the Bluetooth write result. **Set trace** lines include the machine’s raw counters alongside the display count and the latest available left/right position and load samples. After ending the set and confirming release, press **Control-A**, release, press **k**, then **y**. The recording is in **Downloads → Imp-trace.… → screenlog.0**.

For a delayed clock control, send lowercase **p** in the USB monitor, reproduce the delay, copy the **Clock input** line and send **p** again to turn timing off.

## Motion pickup check

With **Voice start** off, **Learning start height** means the dial is waiting for steady, unloaded handles. **Move to start** means it has learned that height. If the prompts cycle while you hold still, **Save Last Set Report.command** can export the last pickup transition and reset, even if a set never started.

## Clock check

1. With the trainer off, confirm **RC34** under **Settings → Firmware version**. From Home, swipe up for Timer, back down for Home, then down for Stopwatch. Check how soon each destination appears on its first visit and when you return a second time.
2. Open **Timer**. At a favorite duration, turn slowly, then turn quickly across a minute boundary. The digits should follow the dial and show the final duration as soon as you stop. Turn the dial to **0:05** and tap **Start**. Watch the stationary border, the seconds reaching **0:00**, and the **Repeat** button. If vibration is enabled, check for two completion pulses.
3. Swipe from Home into **Stopwatch**, tap **Start**, and immediately say **Lap**. Look for **Heard: Lap** and **Lap 1**. Say **Lap** twice more as the stopwatch runs. Watch the digits cross **0:09 → 0:10** and **0:19 → 0:20** with a stationary border. If a lap is missed, note whether the title stayed on **Stopwatch**, showed another word, or showed **Heard: Lap** without adding a split. Try **Split** once.

Open **Settings → Machine diagnostics** to read the last trainer-reported fault saved by the knob. The record survives a knob restart and is replaced by the next reported fault. A healthy reading preserves it. The record carries its source trainer ID and four raw fault words. Check the reporting trainer ID if you have since selected a different trainer. The recorded values preserve what the machine sent. Their physical cause may need manufacturer interpretation. The knob listens for reports on trainers that support notifications or indications. On trainers that provide a readable diagnostic field instead, it samples while idle. A short fault can clear before the knob receives it. **No trainer fault recorded** means the knob has no saved report. For example, the trainer could disconnect before the report reached the knob. See the USB trace below for a set or connection issue.

## Screen sleep check

1. Unzip and install with the handles resting. Open **Settings → Firmware version** to verify **RC34**. Swipe left from Ready, open **Screen sleep**, choose **30 seconds**, tap **Apply**, and return to Ready. You can do this with the trainer off.
2. Note the selected weight. Leave Ready idle until the backlight goes out, then tap the screen once. Ready should wake at the previous brightness. Let it sleep again. Turn the dial once and confirm the weight still shows the value you noted. The next deliberate turn adjusts it.
3. For the connected check, use a familiar light Old School setup. Wait for **Move to start** with the handles at the deck and allow the display to sleep. A recognized pickup should wake it for your usual voice prompt or countdown. The display should stay lit through calibration, working reps, and any Summary or Rest overlay.
4. After release, tap **Ready** if a post-set page is open. Select your preferred timeout and tap **Apply**. Restart and verify the selection. Choose **Off** to keep Ready lit indefinitely.

### Using a rack-mounted bar

The dial uses the same automatic setup for loose handles and a VTS. For a standing shoulder press, you can place the handles at your shoulders before opening Home. If you are clipping cables or repositioning a carriage and want pickup disarmed while you work, stay on **Training**, then swipe back to Home. Once Home learns a steady reference, a clipping or repositioning movement can look just like a pickup. Keep the cables steady with the working resistance released for about one second on Home. Home shows **Learning start height**, followed by **Move to start** once it has the reference. You can keep one or both cables drawn out and take your time. A stationary bar stays idle. With **Voice start** off, a single delayed reading while the handles remain at the learned height can pause pickup. Home shows **Checking start height**. Keep the handles steady while the dial confirms their position. When **Move to start** returns, a new movement can start the countdown. If you changed the handle height during the gap, let the dial learn the new position.

With **Voice start** off, move naturally from the learned position. When **Movement detected · hold steady** appears, settle at your chosen exercise starting height. Fresh movement on either cable, in either direction, can begin the countdown. A slower pickup can qualify after about 5 cm (2 inches) of travel and a steady hold. When moving briskly, the countdown can run while you bring the bar into place. Hold the intended exercise position away from the starting reference. Resistance can engage only after the countdown has elapsed and the dial has seen about half a second of steady, low-tension readings after pickup. Turning **Start countdown** off skips only the timed delay. Returning to the learned position before activation cancels the automatic start.

**Changing from a rack to a shoulder press.** After the set ends and the working resistance releases, you can detach the handles and bring them directly to your shoulders. If a Summary or Rest overlay is open, you can reposition the handles while it is visible. Pickup becomes available on Home. If a pickup cancels before warmup starts, hold the unloaded handles steady at the height where you want to begin. After about one second, **Move to start** means the dial has learned that height. Make a fresh pickup, then settle. A stationary hold alone leaves the dial idle.

**Voice start** and **Voice stop** are independent. Turn **Voice start** on to use the stationary start. On Home, keep the unloaded handles steady where you want to begin, wait for **Say: Start** and say **“Start”** once. Hold that position until calibration begins. During a spoken start countdown, moving before activation cancels it. With Start countdown off, no additional timed delay follows a recognized Start at the established pose. **Start countdown** controls any additional delay. With **Voice start** off, lifting the handles from the learned position initiates the usual pickup. With **Voice stop** on, say **“Stop”** to cancel the countdown or request the end of a set. Automatic stall and rerack finishes remain available with either voice setting. For voice pickup, the knob needs to distinguish your cable position from the fully retracted position. If Home shows **Extend a cable for voice start**, extend one cable clear of that position and hold still for the prompt. Fresh readings must continue through start. **Preparing microphone** means the local recognizer is getting ready. Wait for **Say: Start** before speaking.

**When the trainer has released the working load.** After a credited working rep, the dial can recognize a return to the learned resting position (or the physical deck) if it has seen working load and both cable loads return to their original resting readings. The position and low tension must stay steady for about **2.5 seconds** before it requests a stop. In modes other than Echo, the dial can also recognize a new trainer deload signal followed by that sustained drop, even if the handles stay at another height. Echo’s ordinary load changes during a rep do not establish that a set has ended. If an exceptionally light set produces no distinguishable working-to-rest change, use **End set**.

**When the trainer is still pulling.** Under **Training → Stall → Default**, the trainer governs its own stall response. There is no added fixed wait after which the knob always cuts resistance. If you want the knob to request a stop on a qualifying working-set stall even while the cables still carry load, choose **5 seconds** or another duration from **1 to 10 seconds** before pickup. The dial can recognize a loaded stall even close to the learned shoulder-height position after a short rep. It uses the movement and measured load of the participating cable. The timer begins at qualifying detection, so total time from the first slowdown can exceed the setting. **End set** remains available at any time during an active set.

The dial first sends a stop command. The trainer’s acknowledgment confirms receipt, and the knob can show Summary, Rest or Home. Check physical unloading separately. If working resistance persists, keep control of the equipment and use **Retry stop** when offered.


### Check the automatic finish on your setup

1. Use the same **Training → Stall → 5 seconds** setting as your RC20 check. Turn voice off and Set summary on. On an already verified trainer, use the lowest comfortable load you have verified for a movement you can control. Support the bar or handles at your usual starting height.
2. Let Home learn the position. Unrack or pick up, settle into position and complete the three calibration reps and at least one working rep.
3. Return to the supported starting height. If the trainer still applies working resistance and movement settles, allow the selected five-second stall interval to run while you retain control. Look for the timed-stall cue and post-set screen, then check that resistance actually releases. If it stays active or loaded, use **End set**, or **Retry stop** if offered. End the check there. There is no need to simulate failure under a loaded bar.
4. After a confirmed release in Old School, change directly from the rack setup to handles at standing shoulder height on the same trainer connection. Let Home learn the shoulder position, then make a fresh pickup and settle. Verify that warmup starts from there. With Start countdown on, its timer runs first. Verify that the new set starts while you remain standing at shoulder height.

### How the weight dial works

| Weight turning | First three clicks and deliberate turns | Fourth and later clicks in a brisk turn |
| --- | --- | --- |
| Default | 1 lb / 0.5 kg | 5 lb / 2.5 kg |
| Quick | 5 lb / 2.5 kg | 10 lb / 5 kg |

Clockwise selects the next higher mark. Counterclockwise selects the next lower mark. If the value is already on a mark, the dial advances to the following one in that direction. Switch profiles at any weight. The displayed target stays put until you turn. The fourth click accelerates when all three gaps are under 95 ms in the same direction. A pause of at least 95 ms or a reversal starts again at the fine interval. The Training and Settings lists, mode picker and value editors scroll at most one item per 150 ms in the same direction. Reversing responds on the first click.

| Control | Selectable values |
| --- | --- |
| Old School, TUT, TUT Beast Mode, Pump | **1 kg (2.2 lb) through 220 lb per cable** after the first Old School check. **Per rep** Off or ±1, ±2, ±3 kg per cable, saved separately for each mode. |
| Eccentric Only | **1 kg (2.2 lb) through 220 lb per cable** after the first Old School check |
| Echo | **Hard, Harder, Hardest, Epic** with **100%, 110%, 120%, 130%** eccentric |
| Timer favorites | In the Timer & stopwatch editor. Show or hide the three pinned favorite durations. On by default. |
| Stall stop | **Default** uses the trainer’s own response. Turn to a duration from **1 to 10 seconds** for an automatic stop after a qualifying working-set stall. Five seconds preserves the previous optional timing. On a stall stop, the knob flashes red, shows the selected duration and buzzes if Vibration is on. The separate hands-free rerack stop remains available. |
| Rep counter | Off by default. Beeps, Male voice or Female voice on a paired speaker or AirPods. Warm-ups always beep. Needs the speaker chip (see above). |
| Speaker | Status, Volume, Pair and Disconnect for the speaker or AirPods. |
| Speaker Bluetooth | On by default (V1). Off stops the speaker chip searching for and reconnecting to the paired speaker, and keeps the pairing. Needs speaker chip version 3. |

The stall timer starts once filtered movement qualifies or the trainer reports a qualifying deload on a non-Echo working set. The elapsed time from first slowing down can therefore exceed the selected duration. The knob polls the trainer and requires a fresh change in the deload flag. A flag left over from a prior set or a normal Echo deload alone does not start the timer. Reracking still has its own roughly 2.5-second timer.

Per rep is a trainer-controlled adjustment in kilograms. The TUT target cue and Summary keep comparing measured load with the starting weight you selected. Actual resistance depends on the mode and movement. The cue appears on the knob. The deck keeps its saved LED scheme. [Vitruvian progression and regression](https://knowledge.vitruvianform.com/support/the-training-modes-explained) · [Phoenix packet factory](https://github.com/9thLevelSoftware/Project-Phoenix-MP/blob/86dff642/shared/src/commonMain/kotlin/com/devil/phoenixproject/util/BlePacketFactory.kt) · [Phoenix stall handling](https://github.com/9thLevelSoftware/Project-Phoenix-MP/pull/654)

### Saved settings and set timing

| Setting | Operation |
| --- | --- |
| Firmware version | Shows the installed knob firmware version. Tap to open the read-only page, then tap Back to return to Settings. |
| Fiendish Theme | Off by default (V1). On: Ironforged, Chainbound, Balor Mode, Retribution, Descent and Fury replace Old School, TUT, TUT Beast Mode, Echo, Eccentric Only and Pump wherever a mode name shows, with the Balor poster on the picker and the tinted Balor head on Ready and during sets. Settings and trainer behaviour do not change. |
| Landing screen | On by default (V1). On: the 2-second Imp Dial animation at power-on while Bluetooth starts; a tap or knob turn skips it. Off: straight to Home. |
| Screen rotation | 0 to 345 degrees clockwise in 15 degree steps. Default 0 (Normal). 0, 90, 180 and 270 draw at full speed with sharp text. Other angles are worked out by the dial, so they draw a little slower and slightly softer. Turn the ring until the picture reads upright for the way the dial is mounted, then tap Apply. Taps and swipes turn with the picture, and the ring keeps its direction. Back restores the saved rotation. |
| Screen sleep | Off, 30 seconds, 1 minute, 2 minutes or 5 minutes. Default 1 minute. Turn to select and tap Apply. The backlight sleeps on idle Ready. Training, Settings, workouts, stop recovery and post-set pages stay visible. |
| Set summary | On by default, 30 seconds. Shows trainer-credited working reps, with measured target results for TUT and TUT Beast or peak working load for Echo. |
| Rest timer | On by default, 90 seconds. Set its switch and duration independently from the summary. Both duration dials run from 15 seconds to 10 minutes in 15-second steps. Turning the ring on the live Rest page changes only the current break. |
| Rep reminder | Off by default. Turn the ring one click per working rep from 1 to 99. Off is one click below 1. Apply to save. The reminder appears once at the selected count and counting continues. |
| Start countdown | On by default at 5 seconds. Tap the switch to enable or disable the delay. Turn one click per second from 1 to 10. Off remembers your duration. Back discards and Apply saves. For a preset start, let the initial position settle on Home, move from it and hold at the exercise starting height. With Voice start on, say “Start” at a stationary, unloaded position when prompted. |
| Timer & stopwatch | Show or hide Timer and Stopwatch individually. Both are shown on new installations. Each inherits the previous shared setting on upgrade. |
| Weight ticks | On by default. Shows segmented ticks around the Ready weight selector, independent of Mode shortcut. Off gives the weight selector the plain rim. |
| Voice control | Independent Voice start, Voice stop and Clock voice switches. Enable each one you want. On upgrade, an enabled RC22 voice switch enables both set commands. Clock voice starts off. |
| Rep beats | On by default. A short tap at the top of each working rep, when its number appears, including a rep the trainer then does not count. A rep that did not show at the top taps when the trainer counts it. Warmups and duplicate counts stay quiet. A delayed batch of credits gives one tap. A tap waits up to 0.4 seconds for a rep reminder, TUT target or speed loss buzz to finish, then is skipped. Vibration is the master switch. Test previews the same tap. |
| TUT target cue | On by default. During TUT and TUT Beast Mode, the visual cue follows the per-cable target selected for that set. Each working rep can cue once. |
| Vibration | On by default. Turn it off for visual-only cues. When enabled, the knob requests a buzz for the rep reminder, TUT target cue and end of the rest countdown, as well as an optional stall stop. Tap **Test** in this editor to check the motor offline. |

In either duration editor, tap the **On/Off** control to switch the page on or off, turn the ring to change its saved duration and tap **Apply**. **Back** discards edits. On either live overlay, tap **Ready** to dismiss the pages early.

The longer enabled duration determines when the post-set pages close. Both pages share that deadline, even if you never open the other page. If the rest duration is shorter, its timer can reach zero while both pages remain available through the longer summary duration. Time starts at set end. A normal finish opens Summary first if enabled, otherwise Rest. With both off it opens Ready. Stop recovery takes priority when the write fails. After a normal stop, confirm that resistance has released. Use the pickup sequence above on Home. With voice off, **Move to start** means the dial has learned a resting position and a fresh pickup can start the countdown. With Voice start on, wait for the prompt and say **Start** at this position. An ambiguous or failed start command, a lost connection during an active set, or a failed or retried stop requires both handles to return to the deck.

The segmented gauge follows the selected target in Old School, TUT, TUT Beast Mode, Pump and Eccentric Only. The first tick lights for a positive target up to 10 lb per cable. Each further 10 lb band lights another tick, up to 22 at 220 lb. For example, 30 lb lights three ticks and 120 lb lights twelve. Lit ticks use the selected LED scheme. The remaining ticks are dark gray. The large number gives the exact target per cable in lb or kg. During a set, the rep display and numerical working-load feedback take over. TUT and TUT Beast Mode compare measured resistance to the selected target. Echo shows live and peak measured resistance. The rerack timer operates without a moving indicator.

## Hardware and connection

Ready shows the selected mode, its weight or Echo level, the saved LED ring and three page dots. A fresh installation shows 2.2 lb per cable (1 kg) with a neutral ring. When upgrading from RC5 or earlier, the dial changes either former floor, exactly 9 lb or exactly 4 kg, to 1 kg once. Other valid saved targets and the selected unit carry over. If you later choose 9 lb or 4 kg, the dial remembers it normally. The connection header updates automatically when the trainer powers on. Disconnect any phone app using the trainer. Tap the header to inspect the connection, read the firmware version and find out what the knob is waiting for. Search, choose a compatible advertised trainer ID, and manage automatic connection from the Bluetooth panel. Manual Disconnect releases the connection until you choose Connect or select the trainer again. During a set, the header shows connection information alongside the set controls. Pending stop recovery follows the trainer that was lifting. Give the knob two seconds after changing a weight to save it before switching power off.

If the display stays blank, shows stripes, or the ring counts incorrectly, open the serial console using the port from the installer's “Uploading to” line. For example, if that line showed `/dev/cu.usbmodem1101`, run

```sh
screen /dev/cu.usbmodem1101 115200
```

The console reports initialization, target changes, and Bluetooth state. The panel initialization message reports driver startup. Confirm the actual pixels on the knob.

## Choose the Ready layout

**Training → Mode shortcut** controls where the mode adjustment appears. Tap the highlighted row to switch it. The knob keeps the preference from the older **Show complications** setting. A fresh install starts with it off.

With **Mode shortcut** off, Ready shows the large weight or Echo level with a small **Per rep ›** or **Eccentric ›** shortcut below it in applicable modes. Turn it on to put the adjustment beside the mode name. In either layout, tap the mode name to choose another enabled mode, or tap the adjustment to edit it. Use **Apply** to save the edit or **Back** to cancel.

| Training mode | Value on Ready | Optional shortcut |
| --- | --- | --- |
| Old School, TUT, TUT Beast Mode, Pump | Target weight per cable | **Per rep** |
| Echo | Level from Hard through Epic | **Eccentric** |
| Eccentric Only | Target weight per cable | None |

**TUT Beast Mode** (**Balor Mode** with Fiendish Theme on) is a separate training mode beside **TUT**. In **Training → Training modes**, show or hide each independently. Fresh installs show Old School, TUT, TUT Beast, and Echo. On upgrade, the previous TUT visibility applies to both variants. An active TUT Beast selection stays on Beast. Both variants inherit the old TUT per-rep setting and remember separate values from then on.

The knob retains per-mode preferences. Ready shows any setting that needs to change before pickup can start the selected mode. A mode change never starts a set by itself.

## Prior hardware results

The owner tested Old School, TUT, TUT Beast, Pump and Eccentric Only at 10 lb per cable with Per rep Off where offered. Echo passed at Harder / 100%. Pickup, calibration, working reps and unloading worked. The owner also tested the swipe pages and then confirmed the Home and vibration build worked. The owner subsequently reported that all four RC1 hardware checks passed, covering the slower dial, TUT progression, regression with the optional stall setting, and Echo at a changed eccentric percentage. The owner also confirmed the RC2 weight steps on hardware, the 1 kg selection in the official app, and offline recognition of start and end in RC5.

## Old School first-load check on a fresh knob

This sequence uses the defaults **Voice start → Off** and **Start countdown → On, 5 seconds**.

1. Install with the trainer off and both cables at the deck. Use the supplied handles for this check. Close any phone app connected to the trainer and power it on.
2. Select **Old School**, **1 kg per cable**, and **Per rep → Off**. The first Old School check accepts a starting target from 1 kg through 10 lb per cable. A higher saved target needs to be turned down for this check. Vitruvian publishes an active range beginning at 4 kg per cable. The requested target and actual working resistance can differ. [Hardware specifications](https://knowledge.vitruvianform.com/support/hardware-and-electrical-specifications)
3. Wait for **Move to start**. Pick up one handle and guide it back to the deck before the countdown finishes. The dial should return to Ready without starting a workout. If that check fails, end the test.
4. Pick up again for a light, familiar movement using the handle, keeping it below shoulder height for this first check. Settle into the starting position. This walkthrough starts on the deck to check pickup and cancellation. For later sets, you can preset the handles at exercise height, let the dial learn the unloaded position, then move from it. **Training → Start countdown** lets you turn to any whole second from 1 to 10. The default is 5. The dial shows **Movement detected · hold steady** if the selected delay ends while the handles are still moving. Once the countdown has elapsed and the handle is steady, the knob sends the selected workout configuration. This action can apply resistance.
5. Follow the warmups. The dial displays trainer-reported warmups and working reps. If it stays on **Waiting for trainer reps** or resistance feels unexpected, return the handles and end the check. A completed movement on the dial only counts when supported by machine rep data.
6. After working rep **1**, guide the handles back to the deck. After a measurable working load, both cables returning to the learned resting position and tension for about 2.5 seconds requests a stop. **End set** also requests stop immediately from the UI. A pause in a raised starting position does not count as a return to the deck.
7. After the trainer acknowledges the stop, the dial opens Summary, Rest or Home according to your settings. Return both handles to the deck and check that working resistance has released. While the dial waits for readings, Home shows the current status. You can dismiss either overlay with **Ready** to reach Home. If working resistance persists, use **Retry stop** when offered. A failed stop displays **Stop unconfirmed**. Reconnect to the same trainer and retry. [Trainer support](https://knowledge.vitruvianform.com/support/contact-technical-team-for-machine-assistance)

An unresolved or retried stop requires fresh, low-tension physical-deck readings for about 0.4 seconds to clear the recorded stop. After an acknowledged clean stop on the same connection, the dial can confirm low, settled tension at a raised position and learn a fresh reference for the next pickup. Without a trusted baseline, including after a restart, it allows the 2.50 kg resting reading observed on this trainer plus a 0.25 kg tolerance per cable (2.75 kg maximum). Higher readings keep the next pickup blocked. After a restart, the dial opens Home and sends the pending stop when the same trainer reconnects. If you have opened Settings, the acknowledgment arrives in the background and you stay in Settings. A set summary requires retained set data.

A trainer-credited Old School working rep and a cleared stop unlock the expanded settings. This is saved across normal upgrades. Until that check is complete, the other weight modes accept their earlier 10 lb baseline with Per rep Off. Echo accepts Hard or Harder at 100%. The knob requests a stop on loss of valid cable position data and remembers an unresolved loaded session across restart. Time to release depends on the connection and the trainer. [Vitruvian deload behavior](https://knowledge.vitruvianform.com/support/unlocking-safety-the-intelligent-design-behind-trainer-deload-behaviors)

If **Move to start** never appears, rest both cables and tap the connection header to read the reason. The USB console also prints a **Workout readiness** line. It reports prerequisites such as the connection, cable data and Bluetooth command support. If the first loaded check fails, retain the displayed status and console output for diagnosis.

## Protocol reference

The five weight-selected modes each send one acknowledged 96-byte activation command with their own resistance profile, a fixed three-rep calibration window, open-ended working reps, and a per-cable target converted to kilograms. Eccentric Only also uses its own bottom-of-rep detection window. Echo sends a 32-byte command specifying its level, calibration count and eccentric percentage. The stop path sends an acknowledged reset. The knob uses Phoenix’s completed-rep rules for the trainer’s dedicated rep notifications. [Phoenix activation change](https://github.com/9thLevelSoftware/Project-Phoenix-MP/pull/474) · [Packet factory](https://github.com/9thLevelSoftware/Project-Phoenix-MP/blob/86dff642/shared/src/commonMain/kotlin/com/devil/phoenixproject/util/BlePacketFactory.kt) · [Stop handling](https://github.com/9thLevelSoftware/Project-Phoenix-MP/blob/86dff642/shared/src/commonMain/kotlin/com/devil/phoenixproject/data/repository/KableBleRepository.kt) · [Rep counter](https://github.com/9thLevelSoftware/Project-Phoenix-MP/blob/86dff642/shared/src/commonMain/kotlin/com/devil/phoenixproject/domain/usecase/RepCounterFromMachine.kt)

## Match the lighting

In Phoenix, the current user’s scheme is under **Profile → Preferences → LED**. The knob keeps its own choice by name. On Ready, swipe left, select **LED color** and turn the dial to preview the available schemes. **Back** discards the preview. **Apply** saves the selected scheme, colors the ring, and queues the same three colors and brightness for the trainer. Both buttons return to Settings. **None** turns off the deck lighting and the decorative colored rim. The optional weight gauge uses a neutral highlight when the LED scheme is None. A multicolor preset appears as three sectors around the dial.

**Blue** is a deep navy shade rather than Phoenix's lighter blue. **RGB** and **Custom** are the dial's own, not Phoenix presets. **RGB**, shown as **Tiamat** with Fiendish Theme on, copies Phoenix's hidden Disco Mode: the trainer steps through Blue, Green, Teal, Yellow, Pink, Red and Purple, 300 ms apart. The dial sends a color only while no set is starting, running or stopping, and pauses as soon as the cables leave their resting place, so the trainer keeps whichever color was showing until the cables are at rest again. The dial's own ring stays red, green and blue. After three failed sends in a row it stops and shows **LED send failed**.

**Custom**, last in the list, is a color you make on the dial. **Choose** opens it: pick **Steady** or **Rotating**, then a color from 36 around the ring and one of 21 shades from dark to white. Rotating asks for three colors and ends with a preview where a tap changes one of them. The dial sends the three colors once and the trainer rotates through them at its own pace; Steady sends the same color three times. LEDs cannot show a dark color, only a dim one, so the darkest shade is a quarter of full brightness. To change a saved Custom color, turn to it and tap its name.

To add a color to the list itself, add a line with a name, three RGB values and a brightness to `ready_led_colors.hpp` and install again.

The knob reapplies the saved preset when it reconnects to this trainer. Changes made later in the phone app can be matched by selecting the new preset on the knob. **Waiting for trainer** indicates a pending LED command. If the screen says **LED send failed**, reconnect or select the same scheme and tap **Apply** to retry. A successful Bluetooth send and the observed colors on the physical deck are separate checks.

## Hardware references

- [Phoenix profile LED preferences](https://github.com/9thLevelSoftware/Project-Phoenix-MP/wiki/Settings-and-Data)
- [Phoenix LED packet format](https://github.com/9thLevelSoftware/Project-Phoenix-MP/blob/86dff642/shared/src/commonMain/kotlin/com/devil/phoenixproject/util/BlePacketFactory.kt)

- [Board-specific QSPI panel configuration](https://github.com/orgs/esphome/discussions/3253)
- [Waveshare knob pin assignments](https://github.com/amitn/knobcaster/blob/main/docs/01-hardware.md)
- [Trainer+ per-cable target range](https://knowledge.vitruvianform.com/support/hardware-and-electrical-specifications)

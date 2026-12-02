# Road to the Cage — STM32 version

This folder contains the game source prepared for the existing STM32L476RGTX
USART2 project. The desktop source remains in the parent folder.

## Files

- `roadToTheCage.c` — game logic and artwork, with `runGame()` as its entry point.
- `roadToTheCage.h` — declaration of `runGame()`.
- `gameIO.h` — declarations of the USART interface used by the game.
- `boilerplateIntegration.txt` — exact code and placement instructions for
  the instructor's `main.c`. The game I/O implementations belong in that
  file because `sendMsg()` and `MirrorKey()` are static there.

## CubeIDE setup

1. Back up the working desktop game and your tested CubeIDE project. Work on a
   copy of the CubeIDE project so you can restore the original sample.
2. Import or open the existing `myUSART2app` project in STM32CubeIDE.
3. Copy this folder's `roadToTheCage.c` into the CubeIDE project's
   `Core/Src`. Copy `roadToTheCage.h` and `gameIO.h` into `Core/Inc`.
   Refresh the project in CubeIDE and confirm the new source is included in
   the active build configuration.
4. Open `Core/Src/main.c`. Follow every numbered step in
   `boilerplateIntegration.txt`. Add both includes, paste the I/O code after
   the existing `sendMsg` and fixed `MirrorKey` definitions, connect the
   receive callback, and replace the sample game loop with `runGame()`.
5. Keep the existing initialization order, USART2 configuration, interrupt
   handler, receive re-arm, UART error callback, HAL drivers, and linker script.
   The game source has no `main()`. The only application `main()` remains
   the boilerplate's.
6. Build in CubeIDE. Resolve any errors before flashing. Check the generated
   memory report and map file for your actual build configuration. Review stack
   headroom, including HAL/library calls and interrupts.
7. Connect the board and serial terminal at **115200 baud, 8 data bits,
   no parity, 1 stop bit, no hardware flow control**. Use UTF-8, a monospace
   font, and a terminal at least 90 columns wide. Disable local echo and set
   Enter to send CR, LF, or CRLF.
8. Flash and run. Wait for each prompt, enter one number, then press Enter.
   On Quit the firmware remains idle. Press the board reset button to restart.

## Input and output behavior

- The interrupt callback sends received bytes into a fixed 64-byte line buffer
  only while a choice prompt is active. The foreground copies and clears shared
  state while interrupts are briefly masked, restoring the previous mask.
- Enter submits the line. Blank, out-of-range, alphabetic, multiple-digit and
  overlong lines are rejected. CRLF is treated as one line ending. Characters
  outside an active prompt are discarded, so do not paste a whole playthrough.
- The interface uses the existing fixed `MirrorKey()` to echo a valid choice
  after Enter. Invalid input gets the existing retry message.
- Output is sent as bounded chunks through `sendMsg()`, with LF converted to
  CRLF. Long artwork is streamed without a fixed artwork-size buffer. Strings
  and integer values, including negative values, are emitted separately.
  For example, `gameIOWrite("Rate: "); gameIOWriteNumber(60);
  gameIOWrite("%\n");` prints a percentage without `printf`.
- The title contains UTF-8 block characters. The board transmits bytes; the
  serial terminal must render UTF-8. Other artwork is standard ASCII.
- `HAL_GetTick()` is sampled after the first menu answer to seed `rand()`.
  This uses the player's timing and may still produce repeated seeds. It is
  not a hardware random source and is not suitable for security.
- Continue stores a career in RAM only. Resetting the board or removing power
  clears it. Training and other game rules match the desktop source.

## Test checklist

1. Select Continue before a career exists. Create a fighter. Pause to the
   main menu and continue. Check style, difficulty and stats.
2. Visit each training room, try an incorrect answer, then a correct answer.
   Confirm item markers and player position. Train a skill to 100 and verify
   its maxed option does not start a puzzle or count another session.
3. Test blank input, letters, 0, a value outside the menu range, a multi-digit
   entry, an overlong line, and CR/LF/CRLF. Test input typed while a screen
   is printing; it should be ignored until a prompt is active.
4. Complete the required training sessions. Test the cage, attacks, recovery,
   defense questions, fight result and contract screen.
5. Return to the main menu from the conclusion and continue it. Confirm the
   result and statistics match. Test canceling a new-game overwrite, creating
   a new fighter, and Quit followed by board reset.
6. Repeat with input during long output and with rapid typing. Check that no
   unexpected choice is accepted and monitor UART errors. If HAL reports an
   overrun, check wiring, serial settings, interrupt behavior, and the existing
   error callback.

## Validation and remaining work

The prepared game and the exact I/O block were compiled for Cortex-M4 and
linked in a temporary build using the supplied sample's existing object files,
linker script, and HAL headers, with the corrected MirrorKey shown in the
instructions. A linker warning about an RWX LOAD segment was reported by that
linker configuration. This does not replace a clean CubeIDE build, flash, or
hardware verification. The checked-in sample still has the older unsafe
MirrorKey strlen call, so check the copy you actually open in CubeIDE.

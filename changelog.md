# Version 1.4

## Major Features

- Native support for windowed mode
- Grass may be optionally scaled with zoom
- Elma now uses the local keyboard layout instead of the US layout
- Level menu lists all replays linked to the current level
- Level menu can merge last run with any replay linked to the current level
- Replay maximum duration increased from 1 hour to 828 days
- QGRASS texture is selectable in the internal editor
- Polygons no longer have a per-polygon max vertex count - there is now only a maximum total vertex count for the entire level
- Steam elma.res and Steam LGR13 files are supported

## Major Bug Fixes

- Rewinding replays now correctly reverses apples, arm animations and deaths
- Wide grass polygons are properly rendered at high zoom (Uphill Battle grass bug)
- Bike wheels no longer increase in size by 2.5% while turning
- Wheels no longer spin the wrong way at max speed in replays - the wheel used to spin the wrong way at a speed of 124 (max gas speed is 220) - the glitch now only occurs above a speed of 455
- Large masks and pictures no longer crash, especially at high zoom
- Going out-of-bounds kills the player instead of crashing
- More than 200 apples can be collected in one frame
- Driving a top ten time no longer corrupts the level file if it was modified after loading

## Minor Features

### Gameplay

- Internal level total time is displayed in menu
- All internal levels may be immediately unlocked via the Options
- When saving an internal replay, the internal number and name will be shown instead of QWQUU0XX.lev
- !levinfo prints basic information about the current level
- Save play is enabled for internal level 55 (More Levels)
- Replay saving reminder feature is replaced with Replay autosave feature
- Added an option to autosave replays for Apple Battles
- F6 table title now shows the battle attributes Allow starter, Others Shown and Apple Bugs
- Speedometer works in 2-player mode
- Timer and minimap default visibility for player A may be toggled via Options
- The currently loaded external level is reloaded on enter if it was modified after loading

### Game Rendering

- Bike turn time is configurable
- default.lgr may be overridden with a different lgr file via Options
- Minimap may be made partially opaque via Options
- Foreground and background textures may be individually forced to "ground" and "sky"
- Recorded replays are saved in the renders/rec_filename subfolder
- Screenshots are timestamped and saved as .bmp in the screenshots/ subfolder
- Significantly improved level and lgr loading speeds
- Front grass in front of the bike is properly zoomed
- Level filename may be shown while watching replays via Options

### Checkpoints

- Checkpoint editor has been reworked - use the mouse left/middle/right-click buttons to modify checkpoints
- Open the Help dialog (Ctrl+F1) for more information on the checkpoint editor
- Checkpoint lines can now be diagonal
- Checkpoints are now stored in the checkpoints/ folder instead of in the settings file
- Best times for each checkpoint are now persisted between sessions - right click on a checkpoint time to reset it

### Console and Shortcuts

- Ctrl+G: toggle "ground"/"sky" foreground/background textures
- Ctrl+H: toggle Video Detail (high quality textures)
- !snapshot to save a .bmp of the entire level to the screenshots/ subfolder

### System

- lev/ and rec/ folders no longer have a maximum file limit
- Image RGB values are processed as 24-bit colors instead of 18-bit colors, slightly improving color accuracy
- Pictures are loaded faster by removing a DOS-era 64 KB memory page size limit

### Menu

- Intro scrolling animation will always take 1.15 seconds, regardless of screen resolution
- Intro scrolling animation is now skippable by pressing Enter or Esc, instead of being a setting
- Maximum rows increased from 29 to 200 for high resolutions
- About menu updated
- Save play shows finish time while typing filename
- Background menu balls start centered in the screen
- state.dat is updated after using the Options menu

### Key Input

- Many non-alphanumeric symbols can now be typed in the menu and editor, such as `!`
- Search is improved for replays, internal and external levels. Filter search is enabled for Options
- Search is improved/enabled when in the editor browsing levels, lgrs and pictures
- Numpad NumLock is supported (bike controls linked to numpad always work regardless of NumLock)
- Key repeat can be used for typing and for scrolling up/down the menu
- Mouse wheel scrolls up/down the menu and in the editor
- Menu input dialogs have a cursor to more easily modify input using arrow keys and mouse
- Keys can be unbound via Ctrl+Alt+Enter in the Customize Controls menu

### Errors

- message.inf is no longer required to view error messages, and error messages are in English
- All errors are displayed as internal errors
- error.txt is replaced with eol.log
- Error and warning messages are vertically centered on the screen

### Internal Editor

- Flowers can be created and deleted
- F1+Play enables free camera mode from the editor
- Start object may be inside the ground
- Level descriptions can now be up to 50 characters long
- Create Food tool can select a default gravity and animation via right click
- Delete Vertex tool can also delete polygons
- Level-too-big topology error is improved and now displays level dimensions

### Internal Editor Graphics

- Foreground and background textures are previewed when selecting
- Cursor no longer disappears when inputting a clipping or distance
- Foreground and background textures no longer get reset if texture is not found (warning only). The lgr name will no longer be reset if lgr is not found (warning only).
- Missing pictures, textures and masks will no longer be deleted (warning only)
- Dialog pop-ups (help, topology check, etc) are now vertically centered on the screen

## Minor Bug Fixes

### Game Rendering

- Bikes and kuskis no longer flicker at high zoom
- Apple and flower vertical bobbing scales with zoom
- Timers (best time, flag tag time and current time) are properly centered on the screen
- Minimap icons no longer disappear 1 pixel too early at the edge of the minimap
- Level loading time significantly improved by fixing bug in front grass position calculations
- Out-of-bounds grass and masks no longer crash/freeze the game
- Out-of-bounds pictures to the far left or right no longer prevent other pictures and textures from being rendered
- Extremely vertical grass polygon lines no longer crash the game

### Replay

- Bike and wheel rotation positions are no longer choppy in the first 0.03 seconds of a replay
- Bike and wheel rotation positions are no longer briefly incorrect when rotating through an angle of 0 degrees (upright position)

### System

- The audio device is opened in the menu, instead of when entering a level for the first time and lagging the start of the level
- Enforce lowercase LGR filenames to fix loading issues on case-sensitive filesystems
- Level and replay filenames may have multiple dots (e.g. pack.01.lev)
- Some minor grammatical and spelling mistakes are fixed
- .lev and .rec files no longer leak old data
- Replays no longer crash loading levels with topology errors

### Menu

- Red helmet animation is now smooth after the intro scrolling animation
- Pressing Esc at the startup player creation/selection menu asks to quit instead of quitting immediately

### State

- Disallow duplicate players with identical names
- Warn instead of crash when reaching the max number of players
- When state.dat cannot be opened, show a dialog to give a second chance to save a run's time instead of freezing
- In case of a time tie, the tenth entry in the top ten no longer gets overwritten by the most recent run

### Internal Editor

- Create Picture tool tooltip shows default distance and default clipping instead of 0, Unclipped
- Create Picture window no longer shows incorrect distance/clipping data when selecting a mask
- Move tool tooltip over pictures no longer occasionally shows erroneous clipping value
- Mouse position teleporting is standardized between dragging over the top edge versus left edge
- Changing an apple's animation number or updating the level description correctly marks the level as changed
- Foreground and background texture menu entries are immediately updated after selecting a new LGR
- Save As no longer sometimes silently overwrites existing files
- Save As no longer has a buffer overflow bug

### Internal Editor Graphics

- Editor no longer turns entirely black with some graphics systems
- Mouse position no longer fails to update
- Left-clicking no longer occasionally causes a visual mouse cursor artifact on the screen
- Inconsistent and glitchy mouse clicking behaviour fixed and standardized across all editor windows
- Missing pixels added at some connection points between two polygon lines
- Level description text is properly centered in Level properties
- Mask/texture previews are no longer horizontally truncated
- Tooltip zoom information position no longer shifts around with different zoom values
- Tooltip information no longer occasionally fails to update if a picture is named "aaccbbdd"

## Removed Legacy Features

- Level files are always unlocked, and you can no longer Save Lock
- Disabled upgrading across.res to elma.res
- Disabled autogenerated readme.txt
- Disabled noretrac.inf (software backbuffer)
- Disabled fordit.inf (invert volt buttons)
- Disabled nemmem.inf (2 MB memory check)
- Disabled files.inf (folder instead of elma.res)
- Disabled f_rate.inf (average run FPS)
- Disabled debug function to generate desclist.txt
- Disabled secret 1997 Action SuperCross watermark in Save Play
- Disabled "Thank you for registering the game!" screen when quitting

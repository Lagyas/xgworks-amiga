XGWorks Lite for AmigaOS 3.x (68020 or better)
==============================================

Plays Standard MIDI Files (.mid / .kar, format 0 / 1) and XGworks songs
(.XWS) on a MIDI module (Yamaha XG, Roland GS, GM) through a serial MIDI
interface or CAMD. The full help: XGWorksLite.guide (the Help key in the
window, or MultiView).

XGWorksLite - the window
------------------------
  XGWorksLite [FOLDER] [CLASSIC]

  It opens with the Track View as its main window (as the web / PC
  version) - its toolbar has an icon for every editor and function: New,
  Open, Save, As.., Songs, MIDI, Undo, List, Roll, Staff, Drum, Mixer, XGM,
  Lyric, LyrEd, Texts, Jobs, Trans - and the Transport under it: the big
  position / time display, tempo, signature, Top, -1 bar, +1 bar, Stop,
  Play, Loop, the L / R locators (Set, Go). Closing the Track View ends the
  program.

  MIDI (toolbar), or the menu Setup - MIDI Setup... (Amiga+I): the MIDI
  output - serial.device or CAMD -, the serial device and its unit (e.g.
  duart.device 1), the CAMD link (out.0 ...), Test note (C4, channel 1),
  WinUAE / 88emu (serial.device 0 for WinUAE's MIDI Out, see
  WinUAE-88emu.txt), Default. Taken at once and saved.

  Recording: select a track in the Track View, Rec on in the Transport,
  Play: MIDI In (the same interface's input, or CAMD in.<unit>) is
  recorded on the track's channel until Stop (also after the song's end),
  one Undo step. Setup menu: Record: Replace (else overdub), MIDI Thru
  (what you play is heard; on). No count-in or metronome yet.

  Songs (toolbar): the songs of a folder in a list (default: the last folder, else the
  Songs folder next to the program). Double click or Play plays, Stop stops,
  |< and >| go to the previous / next song; at the end of a song the next one
  starts. Open... picks a song, Folder... a folder.

  Position   drag to move in the song (the settings before that point are
             sent first, so the sounds are right)
  Tempo      25 - 400 %, also while playing
  Transpose  -12 .. +12 half-tones, every channel but the drums (10)
  Reset      Song's own / XG / GM / GS: a System On before the song
  Output     serial.device (31250 baud) or CAMD (camd.library, link out.0)
             - the same as in the MIDI Setup window below
  Screen     Workbench / 16 / 32 / 256 colours: from the next start an own
             screen like the Workbench with these colours (as far as the
             display can: ECS 16, AGA / RTG 256), all the windows on it.

  Mixer...   the 16 parts of the song: sound (program, bank MSB / LSB),
             volume, pan, reverb, chorus, mute (M), solo (S). The values are
             read from the song's setup; a change is heard at once, also while
             playing, and wins over the song's own messages.
             Save into the song writes the changes into the file - over the
             song's own messages, else as new ones right after its reset (the
             first save keeps the old file as .bak). Undo goes back to the
             song's values.
             Under the parts: the song's reverb and chorus type and return
             (XG System Effect, or GS macros for a GS song), saved the same way.
             An .XWS song is saved as <name>.mid next to it.
             Style blocks and WAVE tracks of an .XWS are neither played nor
             saved (the first save keeps them in the .bak).

  Lyrics...  the karaoke window: the chord now (highlighted) and the next
             ones, the line being sung with the sung part highlighted, and
             the next line. Lyrics of XF songs (lyric events, "/" new line,
             "<" new page) and of .kar files (text events) are read.
             Keys: + / - text size (helvetica.font from FONTS:, else the
             screen font), D the letters: plain (no diacritics, any font),
             ISO-8859-2 (Czech / Polish ... with a Central European font)
             or Latin-1. Song texts in Windows-1250 or UTF-8 are converted.

  Tracks...  the tracks: name, channel, mute / solo, new / delete, Undo,
             Save, Save as; Events... opens the Event List of a track: every
             event as a line (0012:1:000  1  Note  C3  100  480) - change the
             line and press Return, Shift+Return inserts, Del deletes;
             Mon after / before / off: the note at the cursor line sounds
             (before: the Down key plays the line it leaves); L moves the
             song position to the line's event. Key signatures: KeySig Eb.
             Shift-click selects lines; Alt+F1 / F2 / F3 Select Same /
             Similar Event, Invert; Ctrl+A all; Ctrl+C / X / V copy, cut,
             paste at the cursor line; Del deletes the selection.
  Master     (Track View menu) Master Track: tempo, time / key signatures
             and markers of the first track as an Event List; Marker List,
             Add Marker at the position, Previous / Next Marker; the
             markers show in the Track View's ruler.

  Roll...    the Piano Roll of the track selected in Tracks: Select / Draw /
             Erase, drag to move, drag the right end for the length, a
             rectangle selects; grid, channel, velocity, zoom; Del, cursor
             keys, A (all), C (copy a bar later), Amiga+C / X / V
             (copy, cut, paste at the song position); a click on the
             ruler sets the song position (Shift: L, Alt: R). Velocities under the notes;
             dragging over them selects the notes of that time range,
             with Draw a straight line there sets their velocities. The lane
             can show a controller instead (pitch bend, modulation, volume,
             pan, expression, sustain, reverb, chorus): select, draw a
             line of events, erase.

  Drums...   the Drum editor: a row per drum (GM names), a column per grid
             step; a click puts / takes a hit; the drum name plays it.
  Texts...   lyrics and chords: text onto notes (typed or a text file;
             "-" syllables, "/" new line, "<" new page), chords onto bars,
             chords -1 / +1, Midimusic export / import, no diacritics.
             Single lyrics and chords: the Event List, Show Lyrics / Chords.

  XGM...     the part editor: a part's sound by name (programs, their
             variations, SFX, drum kits) and the XG part parameters (note
             shift, variation send, vibrato, cutoff, resonance, envelope,
             bend range); saved with the mixer's Save.
  XG Editor (Track View Setup menu, Amiga+G): XGworks' XG Editor from
             its own tables (copy XG4\XGEditor: xgeditor.ini, *.tbl): model,
             System, Reverb / Chorus / Variation / Insertion (type and
             parameters), Multi Part, Drum Setup, EQ; a change is sent at
             once, Insert writes the changes into the song (track 1).
  Lyr.Edit...  the lyrics line by line: click a line, change it, Return.
  Staff...   the notation of a track (grand staff), to read; Q = Display
             Quantize, the shortest note shown (1/4 .. 1/32, 1/16 default).
  New / Close / Save as...  a new song, the song closed, the song as .XWS
             (an XGworks song with its blocks) or .MID by the name.
  Sound banks: click a track's Sound in the Track View (or Track menu
             Sound / bank..., or XGM...): 1. program, 2. bank and sound.
  Track View...  opens with every song (as the web main view): Trk, Ch,
             Name, S, M, Sound and the blocks along the bars: select, drag to
             move (with their events), Create, Repeat, Rename, Delete, Copy /
             Cut / Paste; double click opens the Piano Roll. Buttons Roll, List,
             Demix Ch..., Demix Note... for the clicked track; the right mouse
             button is the Track menu: the editors, Demix by Channel... and
             Demix by Note... (the track or all tracks), Transpose..., Jobs.
             Tools (cycle gadget): Arrow, Pencil (new block on empty bars,
             a block's end longer / shorter), Eraser, Scissors (split at
             the nearest bar), Glue (two blocks into one, Shift: all
             between).
  Jobs...    XGworks' Job menu: Transpose, Velocity / Gate Time Modify,
             Shift Clock, Sort / Separate Chord, Thin Out, Quantize, Create /
             Delete Measure, Transpose Chord, Modify Control Data, Stretch
             Time, Demix by Channel / by Note.

  Sound names: copy ws.ini, inst.ini and all the voice lists (*.ini) of
  your XGworks V4.0 XG4 folder into the XG4 folder next to XGWorksLite -
  every bank: MU2000 / MU128 voices, MU Sampling, VL70-m, PLG boards, GM2
  (else GM names). GS songs: the SC-8850 names from your
  midi-file-editor.html in XG4. The Event List shows the sounds of program changes and
  the drums of drum notes; the Drum editor names its rows after the kit.

  XG Editor: copy the folder XGEditor of your XGworks V4.0 XG4 folder into
  XG4 next to XGWorksLite, so that XG4/XGEditor/xgeditor.ini is there. Only
  xgeditor.ini and the .tbl files are read (about 2 MB); the .mid, .bmp and
  *_VceList.ini files of that folder are not needed. To save room copy
  xgeditor.ini and just the table of your tone generator: its "prmfile="
  line in xgeditor.ini names it (MU1000, the default model: MU2000.tbl;
  MU128: MU128.tbl; MU100: MU100.tbl; MU80: MU80.tbl; MU50: MU50.tbl).
  Without the folder the XG Editor says so and stays empty.

  With MUI installed the window is an MUI window; otherwise (or with CLASSIC)
  the classic GadTools window, which needs nothing extra. Keys in the classic
  window: P or Space = play, S = stop, Esc = quit.

  The settings (folder, reset, output, tempo, letters, text size) are kept in
  ENVARC:XGWorksLite.prefs. From Workbench the tool types FOLDER= and
  CLASSIC work the same.

XGPlay - the Shell command
--------------------------
  XGPlay FILE/A,RESET/K,DEVICE/K,UNIT/K/N,DUMP/S,QUIET/S

  RESET    XG, GM or GS: a System On before the song
  DEVICE   serial device (default serial.device), or CAMD
  UNIT     its unit (default 0; for CAMD the link out.<UNIT>)
  DUMP     print the MIDI messages with their times instead of playing
  QUIET    no time display
  Ctrl+C stops.

Notes
-----
The serial port is opened at 31250 baud (MIDI): close other MIDI programs
first. No ixemul.library is needed.

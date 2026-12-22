# Decisions - music (owner task)

D-MUS-1 | 2026-12-21 23:51 | by: claude | Two original race songs are stored in
assets/music/: cliff-road-charge (D minor, 110 BPM) and midnight-headland
(E minor, 128 BPM), 1:47 each, as MP3 (320 kb/s) and MIDI, with the scripts
that compose and render them in assets/music/source/. | Owner: "add them into
the project and commit them". The WAV masters (38 MB) are left out because the
whole repository is about 2 MB; they are in the project files folder
(race-songs/) and can be re-rendered. The guitar and bass samples are CC BY
3.0, so the game or its docs must carry the credit in assets/music/CREDITS.txt.
Nothing plays the songs yet: the game has no audio code, and both songs end on
a final chord instead of looping.

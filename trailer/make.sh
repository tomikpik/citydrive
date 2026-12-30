#!/bin/bash
# The trailer of CityDrive: docs/media/citydrive.gif for the README, docs/media/citydrive.mp4 with the music of the game, and
# some still pictures (stills.py).
# Every picture is drawn by the code of the game (scenes.c), then put together by film.c. Needs cc, python3, ffmpeg,
# ImageMagick and gifsicle; about a minute. The numbers of the drives (the last but one) are the traffic: chosen by "DRY=1 scenes drive ..." for
# drives without a bump.
set -e
cd "$(dirname "$0")/.."
T=build/trailer; A=.; mkdir -p $T docs/media
SRC=$(for f in car crash town street ground paint auto near photo props colors inverse trap art mq title world; do echo $A/src/$f.c; done)
cc -std=c99 -O2 -w -I$A/src -Itests $A/trailer/scenes.c $SRC -lm -o $T/scenes
cc -std=c99 -O3 -Wall -Wextra $A/trailer/film.c -lm -o $T/film
python3 - $T/palette <<'P'
import sys
sys.path.insert(0, 'tests')
from tones import many_moods
p = many_moods()
open(sys.argv[1], 'wb').write(b''.join(bytes(p[m][k][:3]) for m in (0, 1) for k in range(64)))
P
scene() { local name=$1; shift; $T/scenes "$@" > $T/$name 2> $T/$name.txt; }
#              light car paint, block and way, turns, pictures before and in the film, traffic, speed
scene menu     menu 240 60,138,156,174 &
scene bridge   drive 0 1 5 20 25 3 ssssssss 100 130 41 14000 &
scene downtown drive 0 1 5 10 16 2 RRSLRSR 100 66 6 9000 &
scene map      map 0 61 &
#              ..., pictures before, in the street, over the map (besides two flights of 101) and in the street again, traffic, speed
scene flight   flight 0 1 5 8 14 0 RLSRSL 30 150 60 68 6 9000 &
scene dusk     same 0 1 5 25 21 2 SLRSR 100 130 3 12000 &
scene neon     drive 1 1 5 12 13 0 SLRSR 100 130 9 12000 &
scene turn     drive 1 0 0 23 12 1 RLRLSR 110 130 10 11000 &
scene pickup   drive 1 4 3 26 21 2 SRLSRR 110 130 11 11000 &
scene last     drive 1 1 5 26 19 2 ssRRss 60 250 12 13000 &
scene logo     logo 0 &
#              light car paint, block, traffic, pictures, first direction, the way between the sunshades to the car (which is in motion with picture 240), turns
scene beach    beach 0 1 5 9 1 720 757 "184,135;75,117;43,135;9,150" LSRLLLR &
wait
if grep -H "bumps [1-9]" $T/*.txt; then echo "a drive with a bump: choose other traffic"; exit 1; fi
(cd $A && python3 trailer/music.py $T/music.wav)
# Two films without loss: 25 pictures a second for the video, 50/3 for the GIF. In parts, at the same time.
ALL=2040
film() {  # NAME STEP RATE
    local n=$1 step=$2 rate=$3 k a; : > $T/$n.list
    for k in 0 1 2 3; do
        a=$((k*ALL/4)); echo "file '$n$k.mkv'" >> $T/$n.list
        $T/film $T $step $a $((a+ALL/4)) | ffmpeg -v error -y -f rawvideo -pix_fmt rgb24 -s 1440x1080 -r $rate -i - -c:v libx264rgb -qp 0 -preset ultrafast $T/$n$k.mkv &
    done; wait
    ffmpeg -v error -y -f concat -safe 0 -i $T/$n.list -c copy $T/$n.mkv
}
film video 2 25 & film gif 3 50/3 & wait
ffmpeg -v error -y -i $T/video.mkv -i $T/music.wav -c:v libx264 -preset slow -crf 22 -tune animation -pix_fmt yuv420p -af volume=-1dB -c:a aac -b:a 128k -ar 44100 -movflags +faststart -shortest docs/media/citydrive.mp4 &
# One palette for the whole GIF: the colours of the game exactly, what is left for the Palm and the evening behind it.
ffmpeg -v error -y -i $T/gif.mkv -vf "select='(lt(n,80)+gt(n,630))*not(mod(n,8))+eq(n,380)',scale=720:540:flags=area,tile=4x5" -fps_mode vfr -frames:v 1 $T/wide.png
python3 $A/trailer/palette.py $T/palette $T/wide.png $T/pal.png
ffmpeg -v error -y -i $T/gif.mkv -i $T/pal.png -lavfi "scale=720:540:flags=area[a];[a][1:v]paletteuse=dither=none:diff_mode=rectangle" -loop 0 $T/raw.gif
gifsicle -O3 --no-warnings $T/raw.gif -o docs/media/citydrive.gif
python3 $A/trailer/stills.py $T docs/media
wait
ls -l docs/media

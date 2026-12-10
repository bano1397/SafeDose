#!/bin/bash
# Narrated version. Same real takes; timeline adjusted to fit Shehar Bano's voice-over:
# title card 19 s; terminal take + 6 s hold of its final frame; dashboard take with 3 s of
# unchanged Overview (take time 55-58 s) cut and the still tail after 118.5 s cut; evidence 9 s; end card 11.5 s.
# Voice clips: noise-reduced, loudness-normalised, pauses over 0.55 s tightened, tempo 1.06 (pitch kept). s07: the words "the pump kept running" removed (not supported by the saved failing log).
set -e
cd "$(dirname "$0")/.."
A=../assets; O=project/overlays; S=selected; C=audio/clean; mkdir -p exports
lab() { echo "between(t,$1,$2)"; }
ffmpeg -hide_banner -loglevel error -y \
 -loop 1 -t 19 -framerate 30 -i $A/title_card.png \
 -i $S/02_qnx_terminal.mp4 -i $S/03-08_dashboard.mp4 -i $S/09_evidence_terminal.mp4 \
 -loop 1 -t 11.5 -framerate 30 -i $A/end_card.png \
 -i $O/s2.png -i $O/s3.png -i $O/s4.png -i $O/s5.png -i $O/s6.png -i $O/s7.png -i $O/s8.png -i $O/s9.png \
 -i $O/cap_qnx.png -i $O/cap_evidence.png \
 -i $C/s01.wav -i $C/s02.wav -i $C/s03.wav -i $C/s04.wav -i $C/s05.wav -i $C/s06.wav -i $C/s07_cut.wav -i $C/s08.wav -i $C/s09.wav -i $C/s10.wav \
 -filter_complex "
 [0:v]scale=1920:1080,fps=30,format=yuv420p,setsar=1,fade=t=in:st=0:d=0.8[v0];
 [1:v]scale=1920:1080,fps=30,format=yuv420p,setsar=1,tpad=stop_mode=clone:stop_duration=6,trim=0:21,setpts=PTS-STARTPTS[v1];
 [2:v]scale=1920:1080,fps=30,format=yuv420p,setsar=1,split[d1][d2];
 [d1]trim=0:55,setpts=PTS-STARTPTS[v2a];
 [d2]trim=58:118.5,setpts=PTS-STARTPTS[v2b];
 [3:v]scale=1920:1080,fps=30,format=yuv420p,setsar=1,trim=0:9,setpts=PTS-STARTPTS[v3];
 [4:v]scale=1920:1080,fps=30,format=yuv420p,setsar=1,fade=t=out:st=10.6:d=0.9[v4];
 [v0][v1][v2a][v2b][v3][v4]concat=n=6:v=1:a=0[base];
 [base][5:v]overlay=W-w-40:H-h-36:enable='$(lab 19 23)'[o2];
 [o2][13:v]overlay=(W-w)/2:H-h-90:enable='$(lab 19.5 39.7)'[o2c];
 [o2c][6:v]overlay=W-w-40:H-h-36:enable='$(lab 40 44)'[o3];
 [o3][7:v]overlay=W-w-40:H-h-36:enable='$(lab 55 59)'[o4];
 [o4][8:v]overlay=W-w-40:H-h-36:enable='$(lab 70 74)'[o5];
 [o5][9:v]overlay=W-w-40:H-h-36:enable='$(lab 97 101)'[o6];
 [o6][10:v]overlay=W-w-40:H-h-36:enable='$(lab 112 117)'[o7];
 [o7][11:v]overlay=W-w-40:H-h-36:enable='$(lab 142 146)'[o8];
 [o8][12:v]overlay=W-w-40:H-h-36:enable='$(lab 155.5 159.5)'[o9];
 [o9][14:v]overlay=(W-w)/2:H-h-90:enable='$(lab 156 164.3)',scale=out_range=tv,format=yuv420p[vout];
 [15:a]atempo=1.06,adelay=400:all=1[a1];  [16:a]atempo=1.06,adelay=19300:all=1[a2];
 [17:a]atempo=1.06,adelay=40100:all=1[a3]; [18:a]atempo=1.06,adelay=57100:all=1[a4];
 [19:a]atempo=1.06,adelay=70600:all=1[a5]; [20:a]atempo=1.06,adelay=97000:all=1[a6];
 [21:a]atempo=1.06,adelay=113600:all=1[a7];[22:a]atempo=1.06,adelay=142000:all=1[a8];
 [23:a]atempo=1.06,adelay=156000:all=1[a9];[24:a]atempo=1.06,adelay=164800:all=1[a10];
 [a1][a2][a3][a4][a5][a6][a7][a8][a9][a10]amix=inputs=10:normalize=0:duration=longest,apad,atrim=0:175.5,afade=t=out:st=175.0:d=0.5[aout]" \
 -map "[vout]" -map "[aout]" -t 175.5 -c:v libx264 -preset slow -crf 17 -profile:v high -pix_fmt yuv420p -r 30 -g 60 \
 -c:a aac -b:a 192k -ar 48000 -movflags +faststart exports/SAFEDOSE_FINAL_VIDEO_WITH_VOICEOVER.mp4
ffprobe -v error -show_entries format=duration,size -of default=nw=1 exports/SAFEDOSE_FINAL_VIDEO_WITH_VOICEOVER.mp4

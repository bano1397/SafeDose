#!/bin/bash
# Assembles the final silent video from the raw takes. No speed changes; real timing kept.
set -e
cd "$(dirname "$0")/.."
A=../assets; O=project/overlays
SEL=selected; mkdir -p $SEL exports
cp raw/terminal_qnx_take3.mp4 $SEL/02_qnx_terminal.mp4
cp raw/dashboard_take3.mp4    $SEL/03-08_dashboard.mp4
cp raw/terminal_mac_take1.mp4 $SEL/09_evidence_terminal.mp4
DQ=$(ffprobe -v error -show_entries format=duration -of csv=p=0 $SEL/02_qnx_terminal.mp4)
DD=$(ffprobe -v error -show_entries format=duration -of csv=p=0 $SEL/03-08_dashboard.mp4)
DM=$(ffprobe -v error -show_entries format=duration -of csv=p=0 $SEL/09_evidence_terminal.mp4)
T1=15; T2=$(echo "$T1+$DQ" | bc); T3=$(echo "$T2+$DD" | bc); T4=$(echo "$T3+$DM" | bc); TEND=$(echo "$T4+8" | bc)
echo "segments: title 0-$T1, qnx $T1-$T2, dashboard $T2-$T3, evidence $T3-$T4, end $T4-$TEND"
lab() { echo "between(t,$1,$2)"; }
ffmpeg -hide_banner -loglevel error -y \
 -loop 1 -t 15 -framerate 30 -i $A/title_card.png \
 -i $SEL/02_qnx_terminal.mp4 -i $SEL/03-08_dashboard.mp4 -i $SEL/09_evidence_terminal.mp4 \
 -loop 1 -t 8 -framerate 30 -i $A/end_card.png \
 -i $O/s2.png -i $O/s3.png -i $O/s4.png -i $O/s5.png -i $O/s6.png -i $O/s7.png -i $O/s8.png -i $O/s9.png \
 -i $O/cap_qnx.png -i $O/cap_evidence.png \
 -f lavfi -t $TEND -i anullsrc=r=48000:cl=stereo \
 -filter_complex "
 [0:v]scale=1920:1080,fps=30,format=yuv420p,setsar=1,fade=t=in:st=0:d=0.8[v0];
 [1:v]scale=1920:1080,fps=30,format=yuv420p,setsar=1[v1];
 [2:v]scale=1920:1080,fps=30,format=yuv420p,setsar=1[v2];
 [3:v]scale=1920:1080,fps=30,format=yuv420p,setsar=1[v3];
 [4:v]scale=1920:1080,fps=30,format=yuv420p,setsar=1,fade=t=out:st=7.0:d=1.0[v4];
 [v0][v1][v2][v3][v4]concat=n=5:v=1:a=0[base];
 [base][5:v]overlay=W-w-40:H-h-36:enable='$(lab $T1 $(echo "$T1+4"|bc))'[o2];
 [o2][13:v]overlay=(W-w)/2:H-h-90:enable='$(lab $(echo "$T1+0.5"|bc) $(echo "$T2-0.3"|bc))'[o2c];
 [o2c][6:v]overlay=W-w-40:H-h-36:enable='$(lab 30 34)'[o3];
 [o3][7:v]overlay=W-w-40:H-h-36:enable='$(lab 45 49)'[o4];
 [o4][8:v]overlay=W-w-40:H-h-36:enable='$(lab 60 64)'[o5];
 [o5][9:v]overlay=W-w-40:H-h-36:enable='$(lab 90 94)'[o6];
 [o6][10:v]overlay=W-w-40:H-h-36:enable='$(lab 105 110)'[o7];
 [o7][11:v]overlay=W-w-40:H-h-36:enable='$(lab 135 139)'[o8];
 [o8][12:v]overlay=W-w-40:H-h-36:enable='$(lab $T3 $(echo "$T3+4"|bc))'[o9];
 [o9][14:v]overlay=(W-w)/2:H-h-90:enable='$(lab $(echo "$T3+0.5"|bc) $(echo "$T4-0.2"|bc))'[vout]" \
 -map "[vout]" -map 15:a -c:v libx264 -preset slow -crf 17 -profile:v high -pix_fmt yuv420p -r 30 -g 60 \
 -c:a aac -b:a 128k -movflags +faststart -shortest exports/SAFEDOSE_FINAL_VIDEO_NO_VOICEOVER.mp4
ffprobe -v error -show_entries format=duration,size,bit_rate:stream=codec_name,width,height,r_frame_rate,display_aspect_ratio -of default=nw=1 exports/SAFEDOSE_FINAL_VIDEO_NO_VOICEOVER.mp4

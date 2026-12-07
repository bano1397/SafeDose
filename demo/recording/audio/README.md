# Voice-over goes here
The exported video has a silent stereo AAC track (48 kHz), so editors line it up at 0:00.
Record your narration with `demo/VOICEOVER_GUIDE.md` and save it here, for example `voiceover.m4a`. No AI voice, no music.
To merge it locally once you have it (replaces the silent track; video is not re-encoded):

    ffmpeg -i ../exports/SAFEDOSE_FINAL_VIDEO_NO_VOICEOVER.mp4 -i voiceover.m4a -map 0:v -map 1:a -c:v copy -c:a aac -b:a 192k -shortest ../exports/SAFEDOSE_FINAL_VIDEO.mp4

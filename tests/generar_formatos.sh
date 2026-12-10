mkdir -p /tmp/fmt && cd /tmp/fmt
ffmpeg -y -loglevel error -f lavfi -i "sine=frequency=1000:sample_rate=44100:duration=2,volume=2.4" -ac 2 tono.wav
for e in mp3 flac ogg; do ffmpeg -y -loglevel error -i tono.wav -ac 2 tono.$e; done
ffmpeg -y -loglevel error -f lavfi -i "sine=frequency=1000:sample_rate=44100:duration=2,volume=2.4" -ac 1 mono.mp3
echo x > x.xyz

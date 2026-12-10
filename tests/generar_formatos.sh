# Arma los archivos de prueba de test_formatos en la carpeta temporal del sistema.
D="${TMPDIR:-/tmp}"
cd "$D" || exit 1
ffmpeg -y -loglevel error -f lavfi -i "sine=frequency=1000:sample_rate=44100:duration=2,volume=2.4" -ac 2 fmt_tono.wav
for e in mp3 flac ogg; do ffmpeg -y -loglevel error -i fmt_tono.wav -ac 2 fmt_tono.$e; done
ffmpeg -y -loglevel error -f lavfi -i "sine=frequency=1000:sample_rate=44100:duration=2,volume=2.4" -ac 1 fmt_mono.mp3
echo x > fmt_x.xyz
echo "archivos de prueba en $D"

# Music in packs

A declared music item accepts a mono or stereo PCM16 WAV or Ogg Vorbis file. Use the file's own rate. Add `"loopStart": 22050` to jump to source frame 22050 at the end of the file. A frame contains one sample per channel. Indices start at zero. Omit the field to let the game choose whether to repeat or stop. Existing mono effect WAV files keep their one-minute limit.

The checker opens music files for format, length and loop validation. Playback reads and caches at most 4,096 decoded frames per stream. The WAV container limit is just under 4 GiB. The Vorbis decoder accepts files up to 2 GiB. The engine includes the same stb_vorbis revision as Rayman under its MIT license.

Faithful exports write PCM16 WAV with the source channel count. Test packs write stereo WAV with a loop point. A faithful export can be a short audition of the original sequencer. An exact export round trip selects the original source again.

## Client integration

The game starts or discards a `MusicStream` at its existing event cut. It keeps its pause, repeat and fade policy. `track().rate`, `track().channels` and `track().frames()` describe the source. Use `seek` and `read` for sequential playback, or `pcm_at` for native-frame ranges. Each playback cursor has its own decoder.

Rayman can resolve the descriptor in `start_track` and pass source-frame reads to `port_cd_audio_pump`. Convert from CD sectors at that boundary. Use the track's length and keep the movie cue clock relative to the track start.

Overkill uses the original tune's observed return to choose its default repeat. UGH keeps its music slot and its volume and stop events. Aladdin keeps native voice admission and applies the sequencer's master attenuation to the replacement. Prehistorik 2 has no declared pack music item.

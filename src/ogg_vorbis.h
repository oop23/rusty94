#pragma once
#include <cstdint>
#include <string>
#include <vector>

// Streaming Ogg Vorbis (stb_vorbis, public domain, third_party/stb) for the PS1-style CD tracks: the file is read
// into memory once, the mixer decodes it as it plays.
struct OggStream;
OggStream* oggOpenFile(const std::string& path, int& rate);   // nullptr on error
OggStream* oggOpenBytes(std::vector<uint8_t>&& all, int& rate);
bool readSongFile(const std::string& path, std::vector<uint8_t>& all);
int oggRead(OggStream* s, int16_t* stereo, int frames);         // interleaved stereo; 0 at the end
int oggRate(const OggStream* s);
void oggRewind(OggStream* s);
void oggClose(OggStream* s);

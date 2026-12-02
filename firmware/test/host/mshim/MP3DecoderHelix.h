#pragma once
// Önizleme taklidi: Helix MP3 çözücünün C işlevleri (arduino-libhelix, libhelix-mp3/mp3dec.h).
// Sahte biçim: her çerçeve 0xFF 0xFB ile başlar, 100 bayttır; üçüncü bayt çerçevenin sırasıdır.
// Çözülünce kanal başına 1152 örnek verir: sol = sıra × 100, sağ = -(sıra × 100).
#include <Arduino.h>
typedef void* HMP3Decoder;
enum {
  ERR_MP3_NONE = 0,
  ERR_MP3_INDATA_UNDERFLOW = -1,
  ERR_MP3_MAINDATA_UNDERFLOW = -2,
  ERR_MP3_INVALID_FRAMEHEADER = -6,
};
struct MP3FrameInfo {
  int bitrate, nChans, samprate, bitsPerSample, outputSamps, layer, version;
};
static int g_hxLive = 0, g_hxInits = 0, g_hxRate = 44100, g_hxCh = 2;
static bool g_hxFailInit = false;
static const int HX_FRAME = 100;
struct HxMock {
  int rate = 44100, ch = 2;
};
inline HMP3Decoder MP3InitDecoder() {
  g_hxInits++;
  if (g_hxFailInit) return nullptr;
  g_hxLive++;
  return new HxMock();
}
inline void MP3FreeDecoder(HMP3Decoder h) {
  if (!h) return;
  g_hxLive--;
  delete (HxMock*)h;
}
inline int MP3FindSyncWord(unsigned char* b, int n) {
  for (int i = 0; i + 1 < n; i++)
    if (b[i] == 0xFF && (b[i + 1] & 0xE0) == 0xE0) return i;
  return -1;
}
inline int MP3Decode(HMP3Decoder h, unsigned char** in, int* left, short* out, int) {
  HxMock* m = (HxMock*)h;
  if (*left < HX_FRAME) return ERR_MP3_INDATA_UNDERFLOW;
  if ((*in)[0] != 0xFF || (*in)[1] != 0xFB) return ERR_MP3_INVALID_FRAMEHEADER;
  short v = (short)((*in)[2] * 100);
  m->rate = g_hxRate;
  m->ch = g_hxCh;
  for (int i = 0; i < 1152; i++)
    for (int c = 0; c < m->ch; c++) out[i * m->ch + c] = c ? -v : v;
  *in += HX_FRAME;
  *left -= HX_FRAME;
  return ERR_MP3_NONE;
}
inline void MP3GetLastFrameInfo(HMP3Decoder h, MP3FrameInfo* fi) {
  HxMock* m = (HxMock*)h;
  fi->bitrate = 128000;
  fi->nChans = m->ch;
  fi->samprate = m->rate;
  fi->bitsPerSample = 16;
  fi->outputSamps = 1152 * m->ch;
  fi->layer = 3;
  fi->version = 0;
}

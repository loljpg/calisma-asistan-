// Helix MP3 çözücüsünü yerinde sıfırlar (her şarkının başında; MP3FreeDecoder + MP3InitDecoder yerine).
// Çalarken Bluetooth yığından ~1 KB'lık ses paketleri ayırır (btpaket.h): çözücünün bıraktığı 8 parça bu paketlerin
// arasına dağılırsa yeniden ayırmak başarısız olabilir ("Bellek yetmedi", çalma durur). Burada bellek
// bırakılmaz; Helix'in AllocateBuffers'ında yaptığı temizliğin aynısı yapılır (libhelix 0.9.4,
// libhelix-mp3/buffers.c). Yalnızca müzik yazılımında derlenir (src/music); bilgisayardaki testlerde
// çözücü sahtedir, orada bırakıp yeniden ayırılır.
#include <string.h>
#include "libhelix-mp3/coder.h"

void plHxReset(void* h) {
  MP3DecInfo* d = (MP3DecInfo*)h;
  if (!d) return;
  void* fh = d->FrameHeaderPS;
  void* si = d->SideInfoPS;
  void* sfi = d->ScaleFactorInfoPS;
  void* hi = d->HuffmanInfoPS;
  void* di = d->DequantInfoPS;
  void* mi = d->IMDCTInfoPS;
  void* sbi = d->SubbandInfoPS;
  memset(d, 0, sizeof(MP3DecInfo));
  d->FrameHeaderPS = fh;
  d->SideInfoPS = si;
  d->ScaleFactorInfoPS = sfi;
  d->HuffmanInfoPS = hi;
  d->DequantInfoPS = di;
  d->IMDCTInfoPS = mi;
  d->SubbandInfoPS = sbi;
  if (fh) memset(fh, 0, sizeof(FrameHeader));
  if (si) memset(si, 0, sizeof(SideInfo));
  if (sfi) memset(sfi, 0, sizeof(ScaleFactorInfo));
  if (hi) memset(hi, 0, sizeof(HuffmanInfo));
  if (di) memset(di, 0, sizeof(DequantInfo));
  if (mi) memset(mi, 0, sizeof(IMDCTInfo));
  if (sbi) memset(sbi, 0, sizeof(SubbandInfo));
}

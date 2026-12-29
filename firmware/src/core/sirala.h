#pragma once
// Yer tutmayan sıralama. std::sort her eleman türü için ~1 KB kod üretiyordu (Araçlar'da 20 yerde); burada tek işlev
// var, tür başına yalnız karşılaştırma kalır. Araya sokarak ve ikili aramayla: eşitlerin sırası bozulmaz, karşılaştırma
// sayısı en azdır (adları küçük harfe çevirip karşılaştıran listelerde asıl süre odur). Birkaç yüz elemanlık listeler için.
// Elemanlar bayt bayt taşınır: String, sayı ve bunlardan oluşan yapılar için uygundur (kendi adresini tutan türler değil).
#include <string.h>
#include <vector>

typedef bool (*SrOnce)(const void* f, const void* a, const void* b);
static void srHam(uint8_t* p, size_t n, size_t w, const void* f, SrOnce once) {
  uint8_t t[96];
  for (size_t i = 1; i < n; i++) {
    uint8_t* e = p + i * w;
    if (!once(f, e, e - w)) continue;
    size_t a = 0, b = i - 1;  // e'den sonra gelmesi gereken ilk eleman
    while (a < b) {
      size_t m = (a + b) / 2;
      if (once(f, e, p + m * w)) b = m;
      else a = m + 1;
    }
    memcpy(t, e, w);
    memmove(p + (a + 1) * w, p + a * w, (i - a) * w);
    memcpy(p + a * w, t, w);
  }
}
template <class T, class F>
static void sirala(T* p, size_t n, const F& f) {
  static_assert(sizeof(T) <= 96, "srHam'in ara belleği dar");
  srHam((uint8_t*)p, n, sizeof(T), &f, [](const void* g, const void* a, const void* b) -> bool { return (*(const F*)g)(*(const T*)a, *(const T*)b); });
}
template <class T, class F>
static void sirala(std::vector<T>& v, const F& f) { sirala(v.data(), v.size(), f); }

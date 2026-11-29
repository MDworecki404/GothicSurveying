// Prefiks nazw mierzonych pikiet (tachimetria, GNSS): wpisywany recznie przez gracza, np. T, B, DROGA; numeracja osobno dla kazdego prefiksu.
#pragma once
#include <cctype>
#include <string>

inline constexpr size_t kDetailPrefixMax = 8;

// Nazwa bez koncowych cyfr: "T12" -> "T", "DROGA3" -> "DROGA".
inline std::string DetailPrefixOf(const std::string& name) {
  size_t n = name.size();
  while (n > 0 && std::isdigit((unsigned char)name[n - 1])) n--;
  return name.substr(0, n);
}

// "" = poprawny. Bez koncowej cyfry, bo numer pikiety dopisuje sie do prefiksu i prefiks musialby sie dac z niego odczytac.
inline std::string DetailPrefixProblem(const std::string& t) {
  if (t.empty()) return "wpisz co najmniej jedna litere";
  if (t.size() > kDetailPrefixMax) return "za dlugi prefiks";
  if (!std::isalpha((unsigned char)t[0])) return "prefiks zaczyna sie od litery";
  if (std::isdigit((unsigned char)t.back())) return "prefiks nie moze konczyc sie cyfra";
  return "";
}

// Numer nastepnej pikiety danego prefiksu (pts: dowolny wektor z polem name).
template <class V> int NextDetailNumber(const V& pts, const std::string& prefix) {
  int n = 1;
  for (const auto& q : pts) if (DetailPrefixOf(q.name) == prefix) n++;
  return n;
}

//
// Copyright Rime Developers
// Distributed under the BSD License
//
#ifndef RIME_KEY_XLIT_H_
#define RIME_KEY_XLIT_H_

#include <cstdint>
#include <map>
#include <string>
#include <string_view>
#include <vector>

#include <rime/common.h>

namespace rime {

// Runtime key_xlit projection used to map grouped keys during dictionary
// lookup without rebuilding the schema's prism.
class KeyXlit {
 public:
  KeyXlit() = default;

  bool Load(const string& formula);
  void Clear();

  bool empty() const { return formula_.empty(); }
  const string& formula() const { return formula_; }

  // Expands a grouped spelling into all canonical spellings that map to it.
  // Bytes marked with '1' in literal_mask are kept as-is without expansion.
  void Expand(const string& input,
              vector<string>* results,
              size_t limit = 256,
              std::string_view literal_mask = {}) const;

 private:
  string formula_;
  map<uint32_t, vector<string>> reverse_map_;
};

}  // namespace rime

#endif  // RIME_KEY_XLIT_H_

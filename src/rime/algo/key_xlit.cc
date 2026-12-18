//
// Copyright Rime Developers
// Distributed under the BSD License
//

#include <algorithm>
#include <iterator>

#include <utf8.h>

#include <rime/algo/key_xlit.h>

namespace rime {

namespace {

bool DecodeUtf8(const string& input, vector<uint32_t>* output) {
  if (!output)
    return false;
  output->clear();
  const char* p = input.c_str();
  const char* end = p + input.size();
  while (p < end) {
    const char* before = p;
    uint32_t cp = utf8::unchecked::next(p);
    if (p <= before || p > end)
      return false;
    output->push_back(cp);
  }
  return true;
}

string EncodeUtf8(uint32_t cp) {
  string result;
  utf8::unchecked::append(cp, std::back_inserter(result));
  return result;
}

}  // namespace

void KeyXlit::Clear() {
  formula_.clear();
  reverse_map_.clear();
}

bool KeyXlit::Load(const string& formula) {
  Clear();
  if (formula.empty())
    return true;

  const size_t separator = formula.find('>');
  if (separator == string::npos || separator == 0 ||
      separator != formula.rfind('>') || separator + 1 >= formula.size()) {
    return false;
  }

  const string from = formula.substr(0, separator);
  const string to = formula.substr(separator + 1);
  vector<uint32_t> from_cp;
  vector<uint32_t> to_cp;
  if (!DecodeUtf8(from, &from_cp) || !DecodeUtf8(to, &to_cp))
    return false;
  if (from_cp.empty() || from_cp.size() != to_cp.size())
    return false;

  for (size_t i = 0; i < from_cp.size(); ++i) {
    auto& choices = reverse_map_[to_cp[i]];
    const string canonical = EncodeUtf8(from_cp[i]);
    if (std::find(choices.begin(), choices.end(), canonical) == choices.end()) {
      choices.push_back(canonical);
    }
  }
  formula_ = formula;
  return true;
}

void KeyXlit::Expand(const string& input,
                     vector<string>* results,
                     size_t limit,
                     std::string_view literal_mask) const {
  if (!results)
    return;
  results->clear();
  if (formula_.empty()) {
    results->push_back(input);
    return;
  }
  if (input.empty())
    return;

  vector<string> current{string()};
  const char* p = input.c_str();
  const char* end = p + input.size();
  while (p < end) {
    const char* char_start = p;
    const size_t offset = static_cast<size_t>(char_start - input.data());
    const bool literal =
        offset < literal_mask.size() && literal_mask[offset] == '1';
    const uint32_t cp = utf8::unchecked::next(p);
    if (p <= char_start || p > end)
      break;

    vector<string> choices;
    if (literal) {
      choices.emplace_back(char_start, p - char_start);
    } else {
      auto it = reverse_map_.find(cp);
      if (it != reverse_map_.end()) {
        choices = it->second;
      } else {
        choices.emplace_back(char_start, p - char_start);
      }
    }

    const size_t next_size = std::min(limit, current.size() * choices.size());
    vector<string> next;
    next.reserve(next_size);
    for (const auto& prefix : current) {
      for (const auto& choice : choices) {
        if (next.size() >= next_size)
          break;
        next.push_back(prefix + choice);
      }
      if (next.size() >= next_size)
        break;
    }
    current.swap(next);
    if (current.empty())
      break;
  }
  *results = std::move(current);
}

}  // namespace rime

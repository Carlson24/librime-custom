//
// Copyright RIME Developers
// Distributed under the BSD License
//
#include <filesystem>
#include <fstream>
#include <map>

#include <gtest/gtest.h>
#include <rime/algo/strings.h>
#include <rime/common.h>
#include <rime/dict/dict_compiler.h>
#include <rime/dict/dictionary.h>
#include <rime/dict/prism.h>

namespace rime {

class ToneDictTest : public ::testing::Test {
 protected:
  void SetUp() override {
    WriteFile("tone_dict_test.imported.dict.yaml",
              "# Imported dictionary for tone_dict_test\n"
              "# encoding: utf-8\n"
              "---\n"
              "name: tone_dict_test.imported\n"
              "version: \"0.1\"\n"
              "sort: original\n"
              "...\n"
              "\n"
              "像\txiang4\t100\n"
              "好\thao3\t100\n");
    WriteFile("tone_dict_test.dict.yaml",
              "# Rime test dictionary for disabling tone numbers\n"
              "# encoding: utf-8\n"
              "---\n"
              "name: tone_dict_test\n"
              "version: \"0.1\"\n"
              "sort: original\n"
              "enable_tone: false\n"
              "import_tables:\n"
              "  - tone_dict_test.imported\n"
              "...\n"
              "\n"
              "想\txiang3\t100\n"
              "你好\tni3 hao3\t100\n"
              "啊\ta0\t100\n");
    dict_.reset(new Dictionary("tone_dict_test", {},
                               {New<Table>(path{"tone_dict_test.table.bin"})},
                               New<Prism>(path{"tone_dict_test.prism.bin"})));
    dict_->Remove();
    DictCompiler dict_compiler(dict_.get());
    dict_compiler.set_options(DictCompiler::kDump);
    ASSERT_TRUE(dict_compiler.Compile(path()));
    dict_->Load();
  }

  void TearDown() override {
    dict_.reset();
    std::filesystem::remove("tone_dict_test.dict.yaml");
    std::filesystem::remove("tone_dict_test.imported.dict.yaml");
  }

  void WriteFile(const char* file_name, const char* contents) {
    std::ofstream out(file_name);
    out << contents;
    ASSERT_TRUE(out.good());
  }

  void ReplacePrism(const Syllabary& syllabary) {
    Prism current(path{"tone_dict_test.prism.bin"});
    ASSERT_TRUE(current.Load());
    const uint32_t dict_checksum = current.dict_file_checksum();
    const uint32_t schema_checksum = current.schema_file_checksum();
    current.Close();
    std::filesystem::remove("tone_dict_test.prism.bin");
    Prism stale(path{"tone_dict_test.prism.bin"});
    ASSERT_TRUE(
        stale.Build(syllabary, nullptr, dict_checksum, schema_checksum));
    ASSERT_TRUE(stale.Save());
  }

  void Recompile(int options = 0) {
    dict_.reset();
    dict_.reset(new Dictionary("tone_dict_test", {},
                               {New<Table>(path{"tone_dict_test.table.bin"})},
                               New<Prism>(path{"tone_dict_test.prism.bin"})));
    DictCompiler dict_compiler(dict_.get());
    dict_compiler.set_options(options);
    ASSERT_TRUE(dict_compiler.Compile(path()));
    ASSERT_TRUE(dict_->Load());
  }

  map<string, string> ReadDump() {
    map<string, string> codes;
    std::ifstream fin("tone_dict_test.table.txt");
    string line;
    while (getline(fin, line)) {
      if (line.empty() || line[0] == '#')
        continue;
      auto row = strings::split(line, "\t");
      if (row.size() < 2)
        continue;
      codes[row[0]] = row[1];
    }
    return codes;
  }

  the<Dictionary> dict_;
};

TEST_F(ToneDictTest, ToneNumbersStrippedFromAllTables) {
  auto codes = ReadDump();
  EXPECT_EQ("xiang", codes["\xe6\x83\xb3"]);  // 想
  EXPECT_EQ("xiang", codes["\xe5\x83\x8f"]);  // 像 (imported table)
  EXPECT_EQ("ni hao",
            codes["\xe4\xbd\xa0\xe5\xa5\xbd"]);  // 你好
  EXPECT_EQ("hao", codes["\xe5\xa5\xbd"]);       // 好 (imported table)
  EXPECT_EQ("a", codes["\xe5\x95\x8a"]);         // 啊
}

TEST_F(ToneDictTest, RebuildsOutOfSyncPrism) {
  ReplacePrism(Syllabary{"a1", "xiang3"});
  Recompile();

  Prism prism(path{"tone_dict_test.prism.bin"});
  ASSERT_TRUE(prism.Load());
  EXPECT_EQ(4u, prism.num_syllables());
  EXPECT_TRUE(prism.HasKey("a"));
  EXPECT_FALSE(prism.HasKey("a1"));
  prism.Close();
}

TEST_F(ToneDictTest, RebuildingTableAlsoRebuildsPrism) {
  ReplacePrism(Syllabary{"a1", "b1", "c1", "d1"});
  Recompile(DictCompiler::kRebuildTable);

  Prism prism(path{"tone_dict_test.prism.bin"});
  ASSERT_TRUE(prism.Load());
  EXPECT_EQ(4u, prism.num_syllables());
  EXPECT_TRUE(prism.HasKey("a"));
  EXPECT_FALSE(prism.HasKey("a1"));
  prism.Close();
}

}  // namespace rime

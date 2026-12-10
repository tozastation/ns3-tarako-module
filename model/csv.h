/* -*- Mode:C++; c-file-style:"gnu"; indent-tabs-mode:nil; -*- */
#ifndef TARAKO_CSV_H
#define TARAKO_CSV_H

#include <string>
#include <vector>

namespace ns3 {
namespace tarako {

class Csv
{
public:
  // [C++のお作法] 引数 1 つのコンストラクタには explicit を付けて意図しない暗黙変換を防ぎ、
  // 文字列は const 参照で受け取って不要なコピーを避ける。
  explicit Csv (const std::string& csv_file);

  // [C++のお作法] メンバ変数を変更しないメソッドには const 修飾子を付ける (const-correctness)。
  bool GetCsv (std::vector<std::vector<std::string>>& data, char delim = ',') const;

  // 旧名との後方互換エイリアス
  bool getCsv (std::vector<std::vector<std::string>>& data, char delim = ',') const
  {
    return GetCsv (data, delim);
  }

private:
  // [ns-3のお作法] プライベートメンバ変数には m_ プレフィックスを付けるのが ns-3 標準。
  std::string m_csvFile;
};

} // namespace tarako
} // namespace ns3

#endif /* TARAKO_CSV_H */

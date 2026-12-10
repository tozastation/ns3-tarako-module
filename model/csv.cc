/* -*- Mode:C++; c-file-style:"gnu"; indent-tabs-mode:nil; -*- */
#include "ns3/csv.h"

#include <fstream>
#include <sstream>
#include <string>
#include <vector>

// [C++のお作法] .cc ファイルであっても `using namespace std;` は ns3:: のシンボルと
// 衝突しやすいため避け、std:: を明示する。

namespace ns3 {
namespace tarako {

// [C++のお作法] コンストラクタでは代入ではなくメンバ初期化子リストを使う。
Csv::Csv (const std::string& csv_file)
  : m_csvFile (csv_file)
{
}

bool
Csv::GetCsv (std::vector<std::vector<std::string>>& data, char delim) const
{
  std::ifstream ifs (m_csvFile);
  if (!ifs.is_open ())
    {
      return false;
    }

  std::string buf;
  while (std::getline (ifs, buf))
    {
      // CRLF 改行の末尾 '\r' のみを安全に除去する
      if (!buf.empty () && buf.back () == '\r')
        {
          buf.pop_back ();
        }

      std::vector<std::string> rec;
      std::istringstream iss (buf);
      std::string field;
      while (std::getline (iss, field, delim))
        {
          rec.push_back (std::move (field));
        }

      if (!rec.empty ())
        {
          data.push_back (std::move (rec));
        }
    }

  return true;
}

} // namespace tarako
} // namespace ns3

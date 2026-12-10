# C++ / ns-3 コーディング規約・お作法ガイドライン（`tarako` モジュール）

このドキュメントは、`ns3-tarako-module` および `ns3-tarako-scratch` で守るべき **ns-3 固有の設計お作法** と **モダン C++（C++11 互換）のコーディングルール** をまとめたものです。

---

## 1. ns-3 のお作法（アーキテクチャ・シミュレーション設計）

### 1.1 ノードの振る舞いは `ns3::Application` + `Helper` で実装する
- **NG**: `std::unordered_map<int, NodeData>` の要素への生ポインタ `&node` を `Simulator::Schedule` や `MakeBoundCallback` に渡す。rehash やスコープ外移動でダングリングポインタになりやすく、`Attribute` や `DoDispose()` が使えない。
- **OK**: `ns3::Application` のサブクラス（`TarakoApplication`）を実装し、`ObjectFactory` を持つ `TarakoHelper` で `NodeContainer` に `Install()` する。
  - `GetTypeId()` で `AddAttribute` / `AddTraceSource` を登録し、`Config::SetDefault` や `Helper::SetAttribute` に対応する。
  - `StartApplication()` / `StopApplication()` で定期イベント（`EventId`）の開始・キャンセルを管理する。
  - **`DoDispose()`** で `Simulator::Cancel(m_txEvent)` と保持している `Ptr<NetDevice>` / `Ptr<UniformRandomVariable>` への `nullptr` 代入を行い、循環参照によるメモリリークを防ぐ。
  - コールバック接続は生ポインタではなく `MakeCallback(&TarakoApplication::Method, app)` を使い、ns-3 の参照カウント（`Ptr<>`）で寿命を保護する。

### 1.2 乱数は必ず `ns3::RandomVariableStream` を使う
- **NG**: `std::random_device` や `std::mt19937` を直接使う。実行のたびに結果が変わり、論文の追試・回帰テストが不可能になる。
- **OK**: `Ptr<UniformRandomVariable>` をアプリケーションに保持し、`AssignStreams(int64_t stream)` を実装する。シナリオ側では `CommandLine` で `--run` を受け取り `RngSeedManager::SetSeed(1)` / `RngSeedManager::SetRun(run)` を設定する。

### 1.3 パケット直列化は `ns3::Header` を使う
- **NG**: 構造体を `memcpy` や `(uint8_t*)&payload` でそのまま `Create<Packet>` へ渡す。構造体パディングやホストエンディアンに依存し、非 POD 型（`std::vector` 等）では二重解放でクラッシュする。
- **OK**: `ns3::Header` のサブクラス（`LoRaWANPayloadHeader`, `TarakoGroupMemberHeader`, `TarakoGroupLeaderHeader`, `TarakoGroupDownlinkHeader`）を実装し、`Packet::AddHeader()` / `RemoveHeader()` を使う。
  - 整数は `Buffer::Iterator::WriteHtonU32` / `ReadNtohU32`（ネットワークバイトオーダ）を使う。
  - `double` は `std::memcpy` で `uint64_t` にビット変換してから `WriteHtonU64` / `ReadNtohU64` を使う（`reinterpret_cast` は Strict Aliasing 違反）。
  - `NS_OBJECT_ENSURE_REGISTERED(HeaderClass)` を `.cc` に書く。

### 1.4 イベント通知はグローバル変数ではなく `TracedCallback` を使う
- **NG**: モジュール内にファイルスコープの `std::vector<Event> g_events;` を持つ。テスト間や複数シナリオ間で状態が汚染される。
- **OK**: `Application` に `TracedCallback<const TarakoSimEvent&>`（`AddTraceSource("SimEvent", ...)`）を定義し、シナリオ側で `TraceConnectWithoutContext` してローカル変数へ収集する。

### 1.5 緯度・経度（度）をそのまま `MobilityModel` に渡さない
- **NG**: `Vector(34.993315, 136.967541, 1.0)` のように緯度・経度（度）を直接 `ConstantPositionMobilityModel` に渡す。ns-3 の伝搬損失モデルは座標を**メートル**として距離計算するため、実距離数百 m が数 mm と誤計算される。
- **OK**: `GeographicPositions::GeographicToCartesianCoordinates(lat, lon, alt, GeographicPositions::SPHERE)`（`TarakoUtil::GeographicToCartesian`）でメートル直交座標（ECEF）に変換してから `MobilityModel` へ渡す。元の緯度・経度は可視化ログ用に別メンバ（`m_geoPosition`）へ保持する。

### 1.6 ログ・テスト・ライフサイクルの作法
- **ロギング**: `model/` 配下のライブラリコードでは `std::cout` を使わず、`NS_LOG_COMPONENT_DEFINE` + `NS_LOG_INFO` / `NS_LOG_WARN` に統一する。
- **終了処理**: `Simulator::Destroy()` は全 `Object` の `DoDispose()` を呼んで内部リソースを解放するため、集計ログの書き出しは `Simulator::Run()` の直後、`Simulator::Destroy()` の**前**に行う。
- **テスト一時ファイル**: `/tmp/...` を直書きせず、`TestCase::CreateTempDirFilename("...")` を使う。

### 1.7 `signetlabdei/lorawan` (`v0.3.0`) 利用時の注意点
- `LoraFrameHeader` はデフォルトがダウンリンク扱いなので、NetworkServer でアップリンクを `RemoveHeader` する前に必ず `f_hdr.SetAsUplink()` を呼ぶ。
- `v0.3.0` の `NetworkStatus::GetEndDeviceStatus` 内部に `SetAsUplink()` 忘れの既知バグがあり、ADR 有効時の `LinkAdrAns` (2B) を `LinkAdrReq` (5B) と誤読するため、LoRaWAN アプリケーションペイロードは最低 4 bytes を確保する（`LoRaWANPayloadHeader` は 4 bytes）。

---

## 2. C++ のお作法（安全性・モダン C++・保守性）

### 2.1 `const` 正当性と参照渡し
- 読み取り専用の `std::string`, `std::vector`, `std::unordered_map`, `struct` は値渡しせず **`const T&`** で受ける。
- 範囲ベース `for` でも `for (const auto& item : container)` を使い、暗黙の要素コピーを避ける。
- メンバを変更しないメソッドには `const` を付ける（例: `ToString() const`, `GetCsv(...) const`）。
- 引数 1 つのコンストラクタには `explicit` を付け、初期化は代入ではなく**メンバ初期化子リスト**で行う。

### 2.2 型安全性と表現力
- **`enum class`**: 通常の `enum` ではなく `enum class Status : uint8_t` を使い、暗黙の `int` 変換と名前空間汚染を防ぐ。必要に応じて `operator<<` を定義する。
- **名前付き `struct`**: `std::tuple<int, std::string>` の `std::get<0>` は意図が伝わりにくい。`GroupPeer`, `LeaderCandidate`, `LeaderNodeStatusEntry` のような小さな名前付き構造体を使う。
- **符号なし型**: 件数・サイズ・インデックスには負数になり得ない `uint32_t` / `size_t` を使う。
- **定数**: 状態を持たない定数群は `class` ではなく `namespace TarakoConst { constexpr ... }` で定義する。

### 2.3 初期化・メモリ安全・境界チェック
- **デフォルトメンバ初期化子**: 構造体・クラスの数値・bool メンバは `= 0`, `= 0.0`, `= false` で初期化する。
  - *C++11 注意点*: `ns-3.30.1` は C++11 でビルドされるため、デフォルトメンバ初期化子を持つ `struct` に `{a, b}` 初期化を使う場合は、デフォルトコンストラクタと引数付きコンストラクタを明示定義する。
- **生 `new` / `delete` 禁止**: 動的配列には `std::vector<uint8_t>`、ns-3 オブジェクトには `Ptr<T>` / `Create<T>()` / `CreateObject<T>()` を使う。
- **加算オーバーフロー防止**: デシリアライズ時の境界チェックは `offset + len > size` ではなく `len > remaining - trailer` のように引き算で比較する。
- **コンテナ検索**: 外部入力（受信パケットのアドレス等）でのマップ参照は `at()` ではなく `find()` を使い、未登録キーでの例外クラッシュを防ぐ。
- **全パケット保持の回避**: 統計で件数しか使わない場合は `std::vector<Ptr<Packet>>` ではなく `uint32_t` カウンタを保持する。
- **スレッドセーフな時刻変換**: `std::localtime` ではなく POSIX の `localtime_r` を使う。

### 2.4 エラー処理
- `throw 1;` のような非標準型は投げない。必ず `std::runtime_error` など `std::exception` 派生クラスを投げる。
- `GetObject<T>()` の戻り値など、内部不変条件には `NS_ASSERT_MSG(ptr != nullptr, ...)` を入れる。

### 2.5 ヘッダ衛生・命名規則
- **IWYU (Include What You Use)**: ヘッダ内で使う型（`<cstddef>`, `<cstdint>`, `<string>`, `<vector>` 等）は他ヘッダの間接 include に頼らず明示的に include する。未使用ヘッダは残さない。
- **`using namespace std;` 禁止**: ヘッダ・`.cc` ともに `std::` を明示し、`ns3::` シンボルとの衝突を防ぐ。
- **不要な `extern` 禁止**: C++ の関数宣言はデフォルトで外部リンケージのため `extern` は付けない。
- **インクルードパスとガード**: モジュール公開ヘッダは `"ns3/..."` で統一し、ガード名は `TARAKO_<NAME>_H` とする。
- **命名規則**: クラスのプライベートメンバは ns-3 標準の `m_camelCase`、クラス・メソッドは `PascalCase` に揃える。

---

## 3. PR 提出前チェックリスト

- [ ] `python3 ./waf build` で新規警告・エラーがない
- [ ] `python3 ./test.py -s tarako` が全ケース PASS する
- [ ] 同一 `--run` 番号で 2 回実行し、出力 CSV が完全一致する（再現性確認）
- [ ] `std::random_device` / 生 `new` / 生 `memcpy`（非 POD）/ `throw 1` / `using namespace std;` を持ち込んでいない
- [ ] 新しい定数・クラス・プロトコル挙動に単体テストを追加した

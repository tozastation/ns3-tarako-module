# ns3-tarako-module

**ns-3 上で異種無線（LoRaWAN + BLE）による自律グループ化・消費電力平準化を模擬するためのカスタム C++ モジュール（`tarako`）**です。

> 親リポジトリ（全4リポジトリまとめ）：[research-lorawan-heterogeneous-wireless](https://github.com/tozastation/research-lorawan-heterogeneous-wireless)

## 概要

ns-3 の既存 LoRaWAN モジュール（`signetlabdei/lorawan`）と近距離無線（BLE / LR-WPAN）を組み合わせて、以下の機能をシミュレータ上に実装しています。

- **異種無線ノードの状態管理**：`group_leader`（GL）、`group_member`（GM）、`only_lorawan`（単独ノード）の役割管理と動的切り替え
- **スマートゴミ箱センサモデル**：ゴミ箱状態（`Empty`, `Filled`, `Full`）と東浦町オープンデータ CSV の読み込み
- **電力平準化（GL 交代）**：各ノードの LoRaWAN 消費電力量と BLE 通信回数をペイロードに載せ、残量に余裕のあるノードを次期 GL に選出
- **エネルギー・パケット計測トレーサ**：LoRaWAN / BLE それぞれの消費電力および送受信パケットのトレースと CSV ログ出力

## アーキテクチャ・データ構造

```mermaid
classDiagram
    class TarakoNodeData {
        +int id
        +string belong_to
        +TarakoNodeStatus current_status
        +string leader_node_addr
        +bool EnableGrouping
        +bool EnableEqualization
        +double lora_energy_consumption
        +double ble_energy_consumption
        +LoraNetDevice lora_net_device
        +LrWpanNetDevice lr_wpan_net_device
        +BleNetDevice ble_net_device
        +GarbageBoxSensor sensor
    }

    class TarakoGroupMemberPayload {
        +GarbageBoxStatus status
        +double lora_energy_consumption
        +int cnt_ble
    }

    class TarakoGroupLeaderPayload {
        +vector~tuple~string, GarbageBoxStatus~~ node_infos
    }

    class TarakoGroupDownlink {
        +Mac16Address next_leader_id
    }

    class TarakoUtil {
        +GetGarbageBox(csv_file)
        +GetPairGarbageBox(csv_file, belong_to)
        +GetFirstLeader(...)
        +GetNextGroupLeader(nodes)
    }

    TarakoNodeData --> TarakoGroupMemberPayload : GM送信
    TarakoNodeData --> TarakoGroupLeaderPayload : GL集約送信
    TarakoNodeData --> TarakoGroupDownlink : GL交代通知
    TarakoUtil ..> TarakoNodeData : 初期化・GL選出
```

### イベント処理フロー（`tracer.cc`）

```mermaid
flowchart TD
    A["OnActivateNodeForGroup<br/>定期送信タイマー発火"] --> B{"current_status"}
    B -- "only_lorawan" --> C["LoRaWAN で GW へ直接送信"]
    B -- "group_member (GM)" --> D["BLE/LR-WPAN で GL へ送信<br/>(センサ値 + 消費電力 + BLE回数)"]
    B -- "group_leader (GL)" --> E["バッファ済みの GM データを集約"]
    D --> F["DataIndication (GL側受信)<br/>buffered_packets に格納"]
    E --> G["LoRaWAN で GW へ代理送信"]
    G --> H{"平準化有効 &<br/>交代タイミング?"}
    H -- "Yes" --> I["GetNextGroupLeader で次期 GL 選出<br/>TarakoGroupDownlink を通知"]
    H -- "No" --> J["待機 (次回周期へ)"]
```

## ディレクトリ・ファイル構成

| ファイル | 役割 |
|---|---|
| `model/group_node.h`, `group_node.cc` | `TarakoNodeData`、ノード状態（GL/GM/単独）、各種ペイロード構造体の定義 |
| `model/tracer.h`, `tracer.cc` | 電力変化・NS 受信・ノード起動・BLE/LR-WPAN 送受信のコールバック処理 |
| `model/util.h`, `util.cc` | CSV 読み込み、ゴミ箱状態生成、初回 GL・次期 GL 選出ロジック |
| `model/garbage_station.h` | スマートゴミ箱（燃える/燃えない/資源ごみ）のデータモデル |
| `model/logger.h`, `logger.cc` | シミュレーション結果の CSV ログ出力 |
| `model/csv.h`, `csv.cc` | CSV パーサ |
| `model/const.h`, `node_info.h`, `payload.h`, `node_payload.h` | 定数および従来方式（LoRaWAN 単独）向けノード・ペイロード定義 |
| `helper/tarako-helper.*` | ns-3 ヘルパークラス |
| `wscript` | ns-3（waf）ビルド定義 |

## ns-3 への組み込み方

ns-3.30 のソースツリー内の `src/tarako/` に本リポジトリを配置し、`waf` でビルドして利用します。実行シナリオは [`ns3-tarako-scratch`](https://github.com/tozastation/ns3-tarako-scratch) を参照してください。

```bash
# ns-3.30 ディレクトリ配下にて
git clone https://github.com/tozastation/ns3-tarako-module.git src/tarako
./waf configure --enable-examples --enable-tests
./waf build
```

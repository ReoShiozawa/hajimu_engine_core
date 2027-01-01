# はじむ Engine Core (jp-engine_core)

**v1.3.0** | 元の設計座標は倍精度のまま保持。描画には、原点と許容誤差を決めて単精度のコピーだけを渡せます。

```sh
hajimu pkg add engine_core
hajimu pkg audit
```


**はじむ版 Unity** — C++20/23 によるデータ指向ゲームエンジンコア

[![License: MIT](https://img.shields.io/badge/License-MIT-blue.svg)](LICENSE)
[![Version](https://img.shields.io/badge/version-1.3.0-green.svg)]()
[![C++](https://img.shields.io/badge/C%2B%2B-20%2F23-orange.svg)]()

## 概要

`engine_core` は[はじむプログラミング言語](https://github.com/ReoShiozawa/hajimu)のゲームエンジンコアパッケージです。
Archetype ECS、Work-Stealing JobSystem、RenderGraph、VFS、物理エンジン、オーディオ、ネットワークなど、
モダンなゲームエンジンに必要な基盤をすべて C++20/23 で実装しています。

**はじむスクリプトから完全に日本語 API で操作可能です。**

```
取り込む "engine_core" として エンジン

エンジン["エンジン初期化"]()
変数 プレイヤー = エンジン["エンティティ作成"]()
エンジン["シーン追加"](プレイヤー, "プレイヤー")
エンジン["物理ボディ追加"](プレイヤー, 1.0)
```

## アーキテクチャ

```
┌─────────────────────────────────────────────────┐
│              はじむ Script Layer                  │
│   (日本語 API: エンティティ作成, 物理ステップ...)  │
├────────────────────┬────────────────────────────┤
│   Plugin Bridge    │     engine_core.hjp         │
│   (plugin.cpp)     │     (shared library)        │
├────────────────────┴────────────────────────────┤
│                     C++20/23                     │
├──────┬──────┬──────┬──────┬──────┬──────┬──────┤
│ Core │ ECS  │Input │Scene │ Res  │Render│Phys  │
│      │      │      │      │      │      │      │
│types │entity│input │graph │ vfs  │graph │world │
│memory│comp  │action│trans │asset │back  │      │
│log   │arch  │  map │prefab│mgr   │shader│      │
│refl  │world │      │      │      │      │      │
│task  │sys   │      │      │      │      │      │
│      │query │      │      │      │      │      │
│      │cmd   │      │      │      │      │      │
├──────┴──────┴──────┴──────┴──────┴──────┴──────┤
│  Audio  │  Network  │  Script  │  Build         │
│ spatial │ sync/roll │ hajimu   │ pipeline       │
│ mixing  │  back     │ FFI/hot  │ cooking        │
└─────────┴───────────┴──────────┴────────────────┘
```

## モジュール一覧

| モジュール | ヘッダ | 説明 |
|:--|:--|:--|
| **Core** | `core/types.hpp` | 基本型, Vec2/3/4, Mat4, Quat, Color, Result, Concepts |
|  | `core/memory.hpp` | Arena, Frame, Pool, Linear アロケータ |
|  | `core/log.hpp` | レベル付きロガー (色付きコンソール + ファイル) |
|  | `core/reflection.hpp` | 型情報レジストリ (ENG_REFLECT マクロ) |
|  | `core/task_graph.hpp` | Work-Stealing JobSystem + DAG TaskGraph |
| **ECS** | `ecs/entity.hpp` | Entity ハンドル (Index + Generation) |
|  | `ecs/component.hpp` | SoA ComponentColumn |
|  | `ecs/archetype.hpp` | Archetype テーブル (SoA レイアウト) |
|  | `ecs/world.hpp` | World (Entity/Component/Archetype 管理) |
|  | `ecs/system.hpp` | システムスケジューラ (トポロジカルソート) |
|  | `ecs/query.hpp` | 型安全クエリ (`for_each<Pos, Vel>(...)`) |
|  | `ecs/command_buffer.hpp` | 遅延コマンドバッファ (スレッドセーフ) |
| **Input** | `input/input_system.hpp` | キーボード/マウス/ゲームパッド |
|  | `input/action_map.hpp` | Action ベースマッピング (日本語アクション名) |
| **Scene** | `scene/scene_graph.hpp` | 親子階層, 深さ優先走査 |
|  | `scene/transform.hpp` | Transform + WorldTransform |
|  | `scene/prefab.hpp` | プレハブ (Entity テンプレート) |
| **Resource** | `resource/vfs.hpp` | VFS (`res://` パス, ZIP/メモリ対応) |
|  | `resource/asset_handle.hpp` | 参照カウント付きアセットハンドル |
|  | `resource/resource_manager.hpp` | 非同期ローダー + GC |
| **Render** | `render/render_graph.hpp` | RenderGraph (パス依存グラフ) |
|  | `render/render_backend.hpp` | GPU 抽象インターフェース |
|  | `render/shader_compiler.hpp` | SPIRV/MSL/HLSL/WGSL クロスコンパイル |
| **Physics** | `physics/physics_world.hpp` | 2D/3D 物理 (レイキャスト, コリジョン) |
| **Audio** | `audio/audio_system.hpp` | 空間オーディオ + ミキシング |
| **Network** | `network/net_system.hpp` | 状態同期 + ロールバックネットコード |
| **Script** | `script/script_runtime.hpp` | はじむ FFI ブリッジ + ホットリロード |
| **Build** | `build/build_pipeline.hpp` | アセットクッキング + マルチターゲット |

## はじむ API (37関数)

| カテゴリ | 関数名 | 引数 |
|:--|:--|:--|
| エンジン | `エンジン初期化` | なし |
| | `エンジン終了` | なし |
| | `エンジンバージョン` | なし |
| ECS | `エンティティ作成` | なし |
| | `エンティティ削除` | エンティティID |
| | `エンティティ生存確認` | エンティティID |
| | `エンティティ数` | なし |
| | `アーキタイプ数` | なし |
| | `コマンド実行` | なし |
| シーン | `シーン追加` | エンティティID [, 名前 [, 親ID]] |
| | `シーン削除` | エンティティID |
| | `シーン検索` | 名前 |
| | `シーン親変更` | エンティティID, 親ID |
| | `シーンノード数` | なし |
| 入力 | `キー押下中` | キーコード |
| | `キー押下` | キーコード |
| | `マウス座標` | なし |
| | `入力フレーム開始` | なし |
| | `アクション押下` | アクション名 |
| | `アクション押下中` | アクション名 |
| VFS | `VFSマウント` | プレフィックス, 実パス [, 優先度] |
| | `VFS読込` | 仮想パス |
| | `VFS存在確認` | 仮想パス |
| 物理 | `物理ステップ` | [dt] |
| | `物理ボディ追加` | エンティティID [, 質量] |
| | `物理力適用` | エンティティID, fx, fy, fz |
| | `物理同期` | なし |
| レンダー | `レンダーパス追加` | パス名 |
| | `レンダーコンパイル` | なし |
| | `レンダー実行` | なし |
| | `レンダークリア` | なし |
| ログ | `ログ情報` | メッセージ |
| | `ログ警告` | メッセージ |
| | `ログエラー` | メッセージ |

## ビルド

### 必要要件

- C++20 対応コンパイラ (Clang 16+, GCC 13+, MSVC 2022+)
- CMake 3.25+
- はじむ (`nihongo` コマンド)

### ビルド手順

```bash
cd jp-engine_core
make          # ビルド (CMake + make)
make install  # ~/.hajimu/plugins/engine_core/ にインストール
make test     # テスト実行
make clean    # クリーン
```

### CMake 直接使用

```bash
mkdir build && cd build
cmake .. -DCMAKE_BUILD_TYPE=Release
cmake --build .
```

## 技術仕様

- **言語**: C++20/23 (concepts, std::expected, constexpr, std::span)
- **ECS**: Archetype-based SoA (キャッシュ効率最大化)
- **並列**: Work-Stealing JobSystem (コア数 - 1 ワーカー)
- **メモリ**: Arena / Frame / Pool / Linear アロケータ
- **出力**: `engine_core.hjp` (共有ライブラリ, .hjp 拡張子)

## ファイル構成

```
jp-engine_core/
├── CMakeLists.txt
├── Makefile
├── README.md
├── hajimu.json
├── LICENSE
├── include/engine/
│   ├── engine.hpp              # アンブレラインクルード
│   ├── core/                   # 基盤 (5ファイル)
│   ├── ecs/                    # Entity Component System (7ファイル)
│   ├── input/                  # 入力 (2ファイル)
│   ├── scene/                  # シーン (3ファイル)
│   ├── resource/               # リソース管理 (3ファイル)
│   ├── render/                 # レンダリング (3ファイル)
│   ├── physics/                # 物理 (1ファイル)
│   ├── audio/                  # オーディオ (1ファイル)
│   ├── network/                # ネットワーク (1ファイル)
│   ├── script/                 # スクリプト (1ファイル)
│   └── build/                  # ビルドパイプライン (1ファイル)
├── src/
│   ├── plugin.cpp              # はじむプラグインエントリ
│   ├── core/                   # Core 実装 (4ファイル)
│   ├── ecs/                    # ECS 実装 (4ファイル)
│   ├── input/                  # Input 実装 (1ファイル)
│   ├── scene/                  # Scene 実装 (2ファイル)
│   ├── resource/               # Resource 実装 (2ファイル)
│   ├── render/                 # Render 実装 (2ファイル)
│   ├── physics/                # Physics 実装 (1ファイル)
│   ├── audio/                  # Audio 実装 (1ファイル)
│   ├── network/                # Network 実装 (1ファイル)
│   ├── script/                 # Script 実装 (1ファイル)
│   └── build/                  # Build 実装 (1ファイル)
└── tests/
    └── test_ecs.cpp            # ECS ユニットテスト
```

**ヘッダ: 28ファイル / ソース: 20ファイル / 合計: 48ファイル**

## ライセンス

MIT License — 詳細は [LICENSE](LICENSE) を参照。

## 倍精度の配置・座標変換（実用アプリ向け）

描画用float Transformとは別に、文書・部品配置から4x4のworld行列を求めるf64 APIです。通常配列または数値ベクトルを引数にし、結果はf64数値ベクトル。異常な型・長さ・非有限値・未対応行列・循環等は「無」を返します。

| はじむAPI | 引数 |
|---|---|
| 配置行列 | 平行移動xyz、単位化可能な四元数xyzw、非零スケールxyz |
| 配置合成 | 親の配置行列、子の配置行列 |
| 配置逆行列 | 配置行列 |
| 配置点変換 | 配置行列、位置xyz |
| 配置方向変換 | 配置行列、方向xyz（平行移動なし） |
| 配置法線変換 | 配置行列、法線xyz（逆転置して単位化） |
| 四元数軸角 | 回転軸xyz、角度（度） |
| 四元数合成 | 四元数xyzw、四元数xyzw |
| 四元数補間 | 四元数A、B、補間率0〜1 |
| 座標系変換行列 | 元up軸、先up軸（1=Y,2=Z）、単位倍率 |
| 階層世界行列 | 各配置の親番号、各ローカル4x4を連結した配列 |
| 配置点列変換 | 配置行列、全点xyzの平坦配列 |

行列は右手系・列優先16成分で、平行移動は12..14番です。例えば Z-up mm → Y-up m は座標系変換行列(2,1,0.001)。位置へ適用すると [x,y,z] → [x,z,-y] × 0.001。配置行列自身の基底変換は C × M × C⁻¹ として合成できます。逆行列は正規化した線形部のpivotが1e−12より小さい場合等を拒否します。剛体だけでなく非一様拡縮・反転も表せます。

階層は親番号−1がroot、0始まりの番号で最大4096配置。入力順は任意、再帰を使わず循環・不正番号を拒否してからworld行列の連結列を返します。点列は最大100万点です。無効な結果を途中まで返しません。これらのf64計算は表示や交換の配置を対象とし、CADカーネルの幾何精度や拘束解法の代替ではありません。既存ECSのEntity IDは世代付き、はじむの整数で正確に表現できる範囲だけを扱い、worldを作り直した場合や保存ファイルをまたぐ永久IDではありません。

BUILD_TESTS=ON を指定した CMake test と、はじむ本体から tests/affine_api.jp を実行して確認できます。

## 設計座標と表示座標を分ける

たとえば原点から10億mm離れた部品では、表示用の単精度数値だけで作業すると0.125mmの段差が消えます。設計はf64のまま保持し、表示時だけ近傍の原点を引いてf32へ変換します。変換できない場合は、精度を自動で落とさず「無」を返します。

~~~hajimu
取り込む "../build/engine_core.hjp" として E
変数 部品 = E["精密点列作成"]([0,0,0, 0.125,0,0])
変数 読取 = E["精密点列共有"](部品)
変数 世代 = E["精密点列世代"](部品)
変数 世界 = E["配置行列"]([1000000000,0,0],[0,0,0,1],[1,1,1])
変数 画面座標 = E["表示点列取得"](読取,世代,0,2,世界,[1000000000,0,0],0)
表示(画面座標) // [0,0,0, 0.125,0,0]、f32。設計点は変更しない
変数 次 = E["精密点列更新"](部品,世代,1,[0.25,0,0])
表示(E["精密点列差分"](読取,世代)) // [2,0,1,1]：世代2、点1から1点を描き直す
E["精密点列解放"](部品)
E["精密点列解放"](読取)
~~~

| 操作 | 成功時の結果 |
|---|---|
| 精密点列作成(xyz) | 元データをコピーした新規所有ID。通常の数値配列またはf64ベクトルのみ |
| 精密点列共有(id) / 精密点列解放(id) | 同じ実体を参照する別の読み取り専用ID / 個別IDを閉じたかの真偽 |
| 精密点列世代(id) | 最初は1。実データが変化した時だけ増加 |
| 精密点列取得(id, 世代, 先頭, 点数) | 指定世代の正確なf64ローカル座標コピー |
| 精密点列更新(所有ID, 元世代, 先頭, xyz) | 全点が正当で世代が一致した時だけ確定。同値なら世代を保つ |
| 精密点列差分(id, 既読世代) | [最新世代, 全再読込, 先頭, 点数]。範囲は変更された点を全て含む。範囲内に未変更の点を含み得る |
| 表示点列取得(id, 世代, 先頭, 点数, world行列, 表示原点xyz, 絶対誤差) | f32表示コピー。既存の右手列優先f64変換でworld点を計算し、world単位で原点を引く |

先頭・点数は成分番号でなく**0始まりの点番号**。失敗は「無」（解放だけ「偽」）で、途中結果は返しません。IDはこの実行内のみ有効。所有IDを閉じても最後の共有IDが残る間は読み取れますが、共有IDを所有IDに変更する手段はありません。ワールドクリア・エンジンの初期化／終了では全IDを失効させます。

- 1実体262,144点、全実体の座標配列の確保量32 MiB、同時ID 1,024本。計算や返却用の一時コピーはこの常駐上限と別です。1点はf64が3成分。符号付きゼロも含め、元データのビットが違う時だけ更新として扱います。
- 差分は直近64世代分。既読世代0、または古い履歴なら、安全のため全再読込を返します。最新世代と同じ場合は点数0。未来の世代は拒否します。
- 表示誤差は各成分について「f64 world点と原点との差」と「f32値」の差の保守的上限。IEEE 754 最近接・偶数丸めが前提です。入力・行列で既に失われた精度を回復するものではありません。許容値が小さすぎる、f32範囲外、非有限なら全体を拒否します。f32ベクトルを設計点として直接登録・更新することも拒否します。
- エンジンの浮動小数点描画や既存Asset/Entity IDは置き換えません。画面上の距離を計測の正本にせず、必要な値は指定世代の精密点列から取得してください。

この変更候補には既に配布した `dist/` のビルド成果物の差し替えを含めていません。新APIを試す場合は上記の手順でソースからビルドしてください。

実ランタイムの独立照合：`HAJIMU=/path/to/hajimu ENGINE_PLUGIN=/path/to/engine_core.hjp python3 tests/precise_display.py`。

### ネイティブの既存アセットを読みながら解除する場合

C++の `ResourceManager::pin(AssetHandle<T>)` は、型と読込完了を確認し、データをコピーせず `std::shared_ptr<const T>` を返します。読込中・失敗・別の型・解除済みなら空です。`unload(id)` 後に新しい読者は入れませんが、取得済みの読者はマネージャを破棄した後も読み終えられます。最後の読者が離れると**読込時に対になっていた**解放関数が一度だけ呼ばれます。解放関数が捕まえるオブジェクトも、この読者の寿命まで生きている必要があります。

非同期要求を取り消す場合も同じです。ディスク読込やデコードを強制停止するものではありません。キャンセル中に出来上がったデータは解放し、古い ID への書戻しはしません。IDは同じロード済みライブラリのプロセス内で再発行しません。永続保存・別プロセス・ライブラリ再ロードをまたぐIDではありません。複数回同じパスを読み込んだ資産を自動的に同一視しません。

利用者数を明示管理したい場合は、要求時の1から `retain_ref` / `release_ref` で増減し、`gc()` で0の記録を回収します。C++ハンドルを単に値コピーしてもこの数は増えません。既存の `get()` は単一スレッド用の借用ポインタです。他スレッドが解除し得るなら `pin()` を使ってください。読込中にVFSマウントを書き換えることや、マネージャ自体の破棄とメソッド実行の競合は対象外です。ネイティブのクラスレイアウトが変わるため、C++呼出元も同時に再ビルドしてください。

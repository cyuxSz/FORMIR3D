<div align="center">

<img src="../../imagenes/portada.svg" alt="FORMIR. Build it. Print it. Film it. Play it." width="100%" />

# FORMIR

**ひとつのモデルを、パーツにも、映像にも、ゲームにも。**

パーツを形にし、カットし、テストして、プリント用に保存できます。ここまでは今、ターミナルから使えます。<br />
同じモデルを使う映像、ゲーム、AI の機能は開発中です。

<img src="https://img.shields.io/badge/status-in%20development-e5402f?style=flat-square&labelColor=1b1b1d" alt="status: in development" />
<a href="https://github.com/anomalyco/blood"><img src="https://img.shields.io/badge/written%20in-Blood%200.0.28-ffcb2e?style=flat-square&labelColor=1b1b1d" alt="written in Blood 0.0.28" /></a>
<img src="https://img.shields.io/badge/STL%20%2B%203MF-2b6fd6?style=flat-square" alt="STL + 3MF" />

<sub>[English](../../README.md) · [Español](README_es.md) · [Português (Brasil)](README_pt-BR.md) · [简体中文](README_zh.md) · **日本語**</sub>

<a href="#仕組み">仕組み</a> · <a href="#現在できること">現在できること</a> · <a href="#これから">これから</a> · <a href="#アーキテクチャ">アーキテクチャ</a> · <a href="#試す">試す</a> · <a href="#翻訳">翻訳</a>

</div>

## 仕組み

<img src="../../imagenes/how-it-works.svg" alt="輪郭が閉じたメッシュになり、カットと物理テストを経て STL または 3MF で保存される" width="100%" />

パーツはエンジンのどの段階でも**閉じたメッシュ**のままです。正しい結果を出せない操作は、理由を示して停止します。壊れたパーツを出力することはありません。

物理テストは任意です。カットのあと、そのまま保存できます。

| フォルダー | 内容 |
|---|---|
| `motor/` | エンジン：形状、カット、ねじ穴、エッジ、ファイル。画面はありません |
| `simulacion/` | パーツを物理シーンに変換します。MuJoCo を開くのはシミュレーション中だけです |

## 現在できること

<img src="../../imagenes/cuts.svg" alt="結合、減算、交差" width="100%" />

- **形状：** 箱、円柱、角丸の箱、回転体、直線・円弧・穴を使った 2D 輪郭
- **カット：** パーツの結合、減算、交差
- **ねじ穴：** M2、M2.5、M3、M4。通し穴、皿、円筒頭、ナット、インサートに対応
- **エッジ：** 直線エッジの面取りと丸め
- **参照：** 別のカットをしたあとも同じ面やエッジを見つけます。なくなった場合や判別できない場合は知らせます
- **ファイル：** STL と 3MF（ミリメートル単位）
- **物理：** MuJoCo による落下、衝突、摩擦、質量。結果は推定値です

## これから

<img src="../../imagenes/roadmap.svg" alt="FORMIR の 4 つの道：パーツは利用可能、映像、ゲーム、AI は開発中" width="100%" />

現在このブランチにあるのは**パーツ**だけです。ウィンドウ、ゲーム用の `.glb` ファイル、カメラが動く映像の撮影、Godot との連携は[公開中の pull request](https://github.com/cyuxSz/FORMIR3D/pulls) で開発しています。同じプロジェクトを扱える AI ツールも開発中です。

モジュールは別々にインストールするので、アプリは軽いままです。

## アーキテクチャ

<img src="../../imagenes/architecture.svg" alt="あなたと AI は同じコマンドを使い、汎用の操作で 1 つのプロジェクトを変更する。作ったものは自分のフォルダーに保存される" width="100%" />

あなたと AI は**同じコマンド**で同じプロジェクトを編集します。FORMIR が用意するのは、モデリング、スカルプト、ペイント、ライティング、アニメーション、サウンドといった汎用の操作です。特定の物体、素材、スタイル専用のモジュールはありません。それらは自分で作り、**自分のフォルダー**に保存して再利用します。

<img src="../../imagenes/reuse.svg" alt="フレーズがコマンドになり、モデルになり、確認と修正を経て自分のフォルダーに保存される" width="100%" />

AI は写真と実際の寸法で結果を確認し、修正を繰り返します。気に入ったら保存して、別のプロジェクトに配置できます。

この部分はまだ開発中で、このブランチには入っていません。開発版では、単純なパーツをすでにターミナルから保存できます。次は、AI による保存とテクスチャの保存に対応します。

## 試す

インストーラーはまだないため、自分でビルドします。Windows では Git Bash を使ってください。LLVM が必要です。[Blood 0.0.28](https://github.com/anomalyco/blood/releases/tag/v0.0.28) は `preparar.sh` がダウンロードして検証します。

```sh
git clone https://github.com/cyuxSz/FORMIR3D && cd FORMIR3D
./preparar.sh                 # Blood を ./blood にダウンロード
./construir.sh revisar        # コードを確認
./construir.sh probar         # エンジンのテストを実行
./construir.sh compilar       # ./salida/motor を作成
./salida/motor 13 placa.3mf   # サンプルパーツを保存（1〜17）
```

物理テストには MuJoCo 4.2.0 が必要です。[公式ダウンロード](https://github.com/google-deepmind/mujoco/releases)の `mujoco.dll` を `simulacion/terceros/` にコピーし、`./construir.sh fisica` を実行してください。

## 制限

- 面取りと丸めは曲線に対応していません
- 熱圧入インサートの寸法はメーカーによって異なります。プリント前に確認してください
- 実際のプリントではまだ試していません

## 翻訳

作者は英語とスペイン語で書いています。この文章は **AI の Claude が翻訳**したもので、ネイティブによる確認はまだ受けていません。

不自然なところがあれば、pull request を歓迎します。[貢献の方法](../../CONTRIBUIR.md)（スペイン語）。

## ライセンス

無料で使え、ソースコードも公開しています。作ったものはあなたのもので、販売もできます。エンジンのコードを別のプログラムにコピーしたり、再配布したりすることはできません。詳しくは [LICENCIAS.md](../../LICENCIAS.md)、第三者のコードは [AVISOS.md](../../AVISOS.md) をご覧ください（どちらもスペイン語）。

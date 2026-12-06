# Author: Claude（ファイル全体を Claude が実装。README.md「実装者の記録」参照）
# フキダシ（BallSpeechBubbleComponent）で出す絵文字の PNG を、UI 用のテクスチャとして読み込む UE の Python スクリプト
# （スレッド『鉄球のフキダシ』2026-12-06）。
# 元の PNG: Content/UI/Emoji/Source/（Noto Emoji。ライセンスは同じフォルダの LICENSE と README.md の「クレジット」）
# 読み込み先: /Game/UI/Emoji/T_Emoji_*（UserInterface2D・ミップマップ無し・ストリーミングしない・UI のテクスチャグループ）
# 実行: エディタの「ツール」>「Python スクリプトを実行...」でこのファイルを選ぶ。もう一度実行すると上書きで読み込み直す。
import os
import unreal

DEST = "/Game/UI/Emoji"
SOURCE_DIR = os.path.join(unreal.Paths.project_content_dir(), "UI", "Emoji", "Source")

# (PNG のファイル名, テクスチャの名前)
EMOJIS = [
    ("emoji_u2764.png", "T_Emoji_Heart"),        # ❤️
    ("emoji_u1f3b6.png", "T_Emoji_Notes"),       # 🎶
    ("emoji_u1f44d.png", "T_Emoji_ThumbsUp"),    # 👍
    ("emoji_u1f631.png", "T_Emoji_Scream"),      # 😱
    ("emoji_u1f4a6.png", "T_Emoji_Sweat"),       # 💦
    ("emoji_u1f494.png", "T_Emoji_BrokenHeart"), # 💔
]


def import_one(file_name, asset_name):
    path = os.path.abspath(os.path.join(SOURCE_DIR, file_name))
    if not os.path.exists(path):
        unreal.log_error("ImportSpeechBubbleEmojis: %s がありません" % path)
        return None
    task = unreal.AssetImportTask()
    task.filename = path
    task.destination_path = DEST
    task.destination_name = asset_name
    task.replace_existing = True
    task.automated = True
    task.save = False
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])

    texture = unreal.EditorAssetLibrary.load_asset("%s/%s" % (DEST, asset_name))
    if texture is None:
        unreal.log_error("ImportSpeechBubbleEmojis: %s を読み込めませんでした" % asset_name)
        return None
    texture.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_EDITOR_ICON)  # UserInterface2D (RGBA)
    texture.set_editor_property("mip_gen_settings", unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS)
    texture.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_UI)
    texture.set_editor_property("never_stream", True)
    texture.set_editor_property("srgb", True)
    unreal.EditorAssetLibrary.save_loaded_asset(texture, False)
    return texture


done = [name for file_name, name in EMOJIS if import_one(file_name, name) is not None]
unreal.log("ImportSpeechBubbleEmojis: %d 個を読み込みました: %s" % (len(done), ", ".join(done)))

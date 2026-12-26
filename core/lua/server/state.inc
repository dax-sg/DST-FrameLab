local function restart_notice()
    if pending=="" then return end
    notice("更改尚未生效，请重启当前分片。Restart this shard to apply changes. "..pending)
end
restart_notice()
local tween=compat.tween or flagged(1)
local standalone=compat.external or flagged(32) or loading_status=="standalone-present"
if tween then notice("检测到 DST动画补帧，保留其绘制入口，关闭依赖该入口的 R2 和动画批处理") end
if flagged(2) then notice("动画绘制入口不可用，已让出绘制、R2 和动画批处理") end
if flagged(4) then notice("着色器入口不可用，已跳过着色器缓存及相关绘制优化") end
if flagged(8) then notice("泛光绘制入口不可用，已跳过泛光剔除") end
if flagged(16) then notice("游戏目录中已加载额外代理 DLL，请核对旧补帧、StarveJIT 或独立加速器的安装情况，未修改文件") end
if standalone then notice("独立快速进服或快速跳转正在运行，内置加载器已让出入口") end
local function compatibility()
    return {version="1.12.0", native_build=build,revision=revision, game_build=game_build, native=q(0)==1, feature_mask=q(14), physics_mode=q(58), skipped_steps=q(7), disabled_mask=disabled_mask, fallback_count=retries, last_rejection=last_rejection, flags=code, restart_required=pending~="", restart_options=pending, animation_tween=tween, standalone=standalone,
        draw_unavailable=flagged(2), shader_unavailable=flagged(4), bloom_unavailable=flagged(8),
        local_proxy=flagged(16), duplicate=compat.duplicate==true, legacy_animation=compat.legacy==true,
        starvejit_companion=compat.sj==true, loading_companion=compat.installer==true}
end

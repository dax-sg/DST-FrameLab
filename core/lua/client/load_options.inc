local jump = option("FastJump", 0)
if jump==1 and compat.peer_migration and not compat.external then
    jump=0
    compat.jump_deferred=true
    notice("检测到独立快速加载，跨世界跳转让给该模组。FrameLab 的内存预读设置保持不变。如需切换，请关闭对方的快速穿越世界并重启。")
end
local assets = option("FastAssets", 1)
local workers = option("FastWorkers", 2, 1, 8)
local memory = option("FastMemory", 256, 64, 512)

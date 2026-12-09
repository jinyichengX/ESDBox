#!/bin/bash
# 临时备份+恢复脚本，用 git show 拿 HEAD 里的优化版来编译 benchmark
# 不改源码，只是临时换文件编一下对比
set -e
cd m:/ESDBox/ESDBox_IPGUI/core/composite/blend_color
git show HEAD:ESDBox_IPGUI/core/composite/blend_color/ipgui_blend_color.c > /tmp/blend_color_head.c 2>/dev/null || true
cp ipgui_blend_color.c /tmp/blend_color_disk.c
echo "HEAD 版已备份到 /tmp/blend_color_head.c"
echo "磁盘版已备份到 /tmp/blend_color_disk.c"

#ifndef COIN3D_H
#define COIN3D_H

#include <3ds.h>
#include <stdbool.h>

/* 初始化 3D 银币渲染资源（着色器 + linearAlloc 顶点/索引缓冲）。
 * 幂等：已初始化时直接返回 true。 */
bool coin3d_init(void);

/* 释放 3D 银币显存/线性内存资源（进入视频播放前必须调用）。 */
void coin3d_release(void);

/* 查询 3D 银币渲染资源是否处于就绪状态。 */
bool coin3d_is_ready(void);

/* 推进旋转与周期性上下浮动/跳动动画（dt 为秒，例如 1.0f / 60.0f）。 */
void coin3d_update(float dt);

/* 在当前已开启的 citro2d 上屏场景中居中渲染旋转银币，
 * 并在完成后自动恢复 citro2d 渲染管线状态。 */
void coin3d_draw(void);

#endif

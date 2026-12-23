// SPDX-License-Identifier: GPL-3.0-or-later
// 设备画像（device profile）—— 几何差异的唯一入口。
//
// 为什么用显式预设而不是运行时读屏：haasui 兼容套件里的 readConfiguration 是**应用适配层**，
// 不是 Falcon 内置 JSAPI；E7 Pro 宿主没有暴露读 falcon config 的入口，而
// profileFromFalconConfig 的"宽<高 ⇒ 横屏设备"启发式对 E7 Pro 会误判
// （它是真·竖屏 480×640、direction=0，套用启发式会得到 uiRotation=270）。
// 因此这里直接给 layout，不做推导。真机接回后如能读到 falcon config，再切回推导路径。
//
// 仅在构建目标为 e7pro 时被 app.js 使用；X5 目标完全不走这条路径。

export const DEVICE_PROFILES = {
  // 有道听力宝 E7 Pro / Rockchip RV1106G
  // 实测来源见 docs/E7PRO_PORT.md：/dev/fb0 = 480x640 @16bpp、stride=960、rotate=0、
  // virtual_size 等于可见尺寸（无双缓冲）。视口宽度取物理宽 480，页面按竖屏设计。
  e7pro: {
    id: 'e7pro',
    model: 'YDLE7P',
    platform: 'rockchip-rv1106g',
    libc: 'uclibc-ng-1.0.43',
    layout: {
      logicalWidth: 480,
      logicalHeight: 640,
      videoRotation: 0,
      uiRotation: 0,
      viewPortWidth: 480,
      xOffset: 0,
      yOffset: 0,
    },
    // 媒体后端能力：native 侧已经按 PLAYER_DEVICE=1 编译，这里只给 JS 决策用。
    media: {
      hardDecode: false,
      framebufferBpp: 16,
      doubleBuffer: false,
      audioOut: 'ffmpeg-alsa',
      targetFps: 18,
    },
  },
}

export function getDeviceProfile(target) {
  return (target && DEVICE_PROFILES[target]) || null
}

// 与 haasui 模板 pageStyles() 同形状：root 是铺满物理屏的外层，content 是逻辑绘制区。
// uiRotation=0 时两者同尺寸，不做旋转变换。
export function pageStyles(profile) {
  const { logicalWidth: width, logicalHeight: height, uiRotation } = profile.layout
  const root = { width: `${uiRotation ? height : width}px`, height: `${uiRotation ? width : height}px` }
  const content = { width: `${width}px`, height: `${height}px` }
  if (uiRotation) {
    Object.assign(content, {
      position: 'absolute', transformOrigin: '0px 0px',
      left: uiRotation === 90 ? `${height}px` : '0px',
      top: uiRotation === 270 ? `${width}px` : '0px',
      transform: `rotate(${uiRotation === 270 ? -90 : 90}deg)`,
    })
  }
  return { root, content }
}

// 阅读页文本区尺寸。readex-nt 原值（800×254 横屏 → 624×230）本身就是"屏宽减去左右轨
// 与内边距"的结果：800-68-76-32=624、254-24=230。因此这里保留同一公式，把屏幕宽高
// 换成画像值即可，竖屏不必另写一套魔数。CSS 侧 .reader-layout-center 是 flex:1，
// 已随屏自适应；只有 JS 分页数学需要这个显式尺寸。
const RAIL_LEFT = 68
const RAIL_RIGHT = 76
const TEXT_X_PADDING = 32
const TEXT_Y_PADDING = 24

export function textGeometry(profile) {
  if (!profile || !profile.layout) return { width: 624, height: 230 }
  const { logicalWidth, logicalHeight } = profile.layout
  if (logicalHeight > logicalWidth) {
    // Portrait reader uses a compact top bar + bottom action row instead of side rails.
    return {
      width: Math.max(160, logicalWidth - TEXT_X_PADDING),
      height: Math.max(120, logicalHeight - 56 - 64 - TEXT_Y_PADDING),
    }
  }
  return {
    width: Math.max(160, logicalWidth - RAIL_LEFT - RAIL_RIGHT - TEXT_X_PADDING),
    height: Math.max(120, logicalHeight - TEXT_Y_PADDING),
  }
}

// screenX/screenY 只转一次；pageX/pageY 已由 Falcon 变换过，不能再动。
export function logicalScreenEvent(event, profile) {
  const uiRotation = profile && profile.layout ? profile.layout.uiRotation : 0
  if (!event || !uiRotation || event.__falconLogicalScreen) return event
  const copyPoint = (point) => {
    if (!point || typeof point.screenX !== 'number' || typeof point.screenY !== 'number') return point
    return uiRotation === 270
      ? { ...point, screenX: profile.layout.logicalWidth - point.screenY, screenY: point.screenX }
      : { ...point, screenX: point.screenY, screenY: profile.layout.logicalHeight - point.screenX }
  }
  const result = { ...copyPoint(event), __falconLogicalScreen: true }
  for (const key of ['touches', 'changedTouches']) {
    if (event[key]) result[key] = Array.from(event[key], copyPoint)
  }
  return result
}

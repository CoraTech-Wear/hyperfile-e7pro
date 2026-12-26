<template>
  <div class="app-page">
    <div class="app-topbar">
      <div class="icon-btn" @click="goBack"><image class="material-icon" src="/assets/icons/arrow_back.png" /></div>
      <text class="app-title">更新设置</text>
      <div class="top-spacer"></div>
      <div class="icon-btn" @click="openNotifications"><image class="material-icon" src="/assets/icons/history.png" /></div>
    </div>
    <div class="miuix-card component-settings-card">
      <text class="section-heading">更新来源</text>
      <text class="setting-description">设备：Youdao E7 Pro（RV1106G / uClibc-ng）</text>
      <text class="setting-description">仓库：CoraTech-Wear/hyperfile-e7pro</text>
      <text class="setting-description">更新频道：E7PRO-CHANNEL（滚动发布）</text>
      <text class="setting-description">此设备固定使用 E7 Pro 专用更新包，不会读取主线 HyperFile 的稳定版或开发版。</text>
    </div>
  </div>
</template>
<script>
export default {
  name: 'app-update-settings',
  data() { return {} },
  methods: {
    openNotifications() { $falcon.navTo('notifications') },
    goBack() { this.$page.finish() }
  }
}
</script>
<style lang="less">
@import '../../styles/material.less';
 .component-settings-card { width:auto; margin:12px; padding:16px; border-radius:16px; background-color:@surface-container; }
.about-channel-switch { margin-top:6px; flex-direction:row; }
.about-channel-option { min-width:62px; height:30px; margin-right:6px; padding:0 10px; align-items:center; justify-content:center; border-radius:15px; background-color:@surface-container; }
.about-channel-option-active { background-color:@primary-container; }
.about-channel-option-label { color:@on-surface-variant; font-size:11px; }
.about-channel-option-label-active { color:@on-primary-container; font-size:11px; font-weight:bold; }
</style>

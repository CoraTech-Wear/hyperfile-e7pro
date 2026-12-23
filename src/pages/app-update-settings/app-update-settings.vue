<template>
  <div class="app-page">
    <div class="app-topbar">
      <div class="icon-btn" @click="goBack"><image class="material-icon" src="/assets/icons/arrow_back.png" /></div>
      <text class="app-title">更新设置</text>
      <div class="top-spacer"></div>
      <div class="icon-btn" @click="openNotifications"><image class="material-icon" src="/assets/icons/history.png" /></div>
    </div>
    <div class="miuix-card component-settings-card">
      <text class="section-heading">更新频道</text>
      <div class="about-channel-switch">
        <div :class="channel === 'stable' ? 'about-channel-option about-channel-option-active' : 'about-channel-option'" @click="setChannel('stable')"><text :class="channel === 'stable' ? 'about-channel-option-label-active' : 'about-channel-option-label'">稳定版</text></div>
        <div :class="channel === 'dev' ? 'about-channel-option about-channel-option-active' : 'about-channel-option'" @click="setChannel('dev')"><text :class="channel === 'dev' ? 'about-channel-option-label-active' : 'about-channel-option-label'">开发版</text></div>
      </div>
      <text v-if="status" class="setting-description">{{ status }}</text>
    </div>
  </div>
</template>
<script>
import { fs } from '../../utils/FileSystem/FileSystem.js'
const DIR = '/userdisk/HyperFile_Data'
const FILE = DIR + '/update-settings.json'
export default {
  name: 'app-update-settings',
  data() { return { channel: 'stable', status: '' } },
  created() { this.load() },
  methods: {
    async load() {
      try {
        const value = JSON.parse(String(await fs.readFile(FILE) || '{}'))
        this.channel = value.channel === 'dev' ? 'dev' : 'stable'
      } catch (e) { this.channel = 'stable' }
    },
    async setChannel(value) {
      this.channel = value === 'dev' ? 'dev' : 'stable'
      try {
        await fs.mkdir(DIR)
        await fs.writeFile(FILE, JSON.stringify({ channel: this.channel }))
        this.status = '已保存'
      } catch (e) { this.status = '保存失败' }
    },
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

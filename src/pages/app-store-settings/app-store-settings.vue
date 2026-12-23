<template>
  <div class="app-page">
    <div class="app-topbar">
      <div class="icon-btn" @click="goBack"><image class="material-icon" src="/assets/icons/arrow_back.png" /></div>
      <text class="app-title">Apps Gallery 设置</text>
      <div class="top-spacer"></div>
      <div class="icon-btn" @click="openNotifications"><image class="material-icon" src="/assets/icons/history.png" /></div>
    </div>
    <div class="miuix-card component-settings-card">
      <text class="section-heading">应用通道</text>
      <div class="about-channel-switch">
        <div :class="channel === 'release' ? 'about-channel-option about-channel-option-active' : 'about-channel-option'" @click="setChannel('release')"><text :class="channel === 'release' ? 'about-channel-option-label-active' : 'about-channel-option-label'">Release</text></div>
        <div :class="channel === 'dev' ? 'about-channel-option about-channel-option-active' : 'about-channel-option'" @click="setChannel('dev')"><text :class="channel === 'dev' ? 'about-channel-option-label-active' : 'about-channel-option-label'">Nightly</text></div>
      </div>
      <div class="setting-divider"></div>
      <text class="section-heading">下载源</text>
      <input class="component-settings-value" v-model="proxyPrefixes" placeholder="https://gh-proxy.com/ https://ghproxy.net/" />
      <div class="file-operation-button" @click="save(true)"><text class="file-operation-label">保存下载源</text></div>
      <text v-if="status" class="setting-description">{{ status }}</text>
    </div>
  </div>
</template>
<script>
import { fs } from '../../utils/FileSystem/FileSystem.js'
const DIR = '/userdisk/HyperApps_Root/config'
const FILE = DIR + '/apps-gallery.json'
const OLD_APP = '/userdisk/HyperFile_Data/apps/settings.json'
const OLD_COMPONENT = '/userdisk/HyperFile_Data/components/settings.json'
export default {
  name: 'app-store-settings',
  data() { return { channel: 'release', proxyPrefixes: '', status: '' } },
  created() { this.load() },
  methods: {
    async load() {
      let value = {}
      try { value = JSON.parse(String(await fs.readFile(FILE) || '{}')) || {} } catch (e) {}
      if (!value.channel && !value.proxies) {
        try {
          const old = JSON.parse(String(await fs.readFile(OLD_APP) || '{}'))
          if (old.channel === 'dev') value.channel = 'dev'
        } catch (e) {}
        try {
          const old = JSON.parse(String(await fs.readFile(OLD_COMPONENT) || '{}'))
          if (old.proxyPrefix) value.proxies = old.proxyPrefix
        } catch (e) {}
      }
      this.channel = value.channel === 'dev' ? 'dev' : 'release'
      this.proxyPrefixes = Array.isArray(value.proxies) ? value.proxies.join(' ') : String(value.proxies || '')
      this.proxyPrefixes = this.proxyPrefixes.trim().replace(/\s+/g, ' ')
      await this.save(false)
    },
    async setChannel(value) {
      this.channel = value === 'dev' ? 'dev' : 'release'
      await this.save(true)
    },
    async save(showStatus) {
      try {
        await fs.mkdir(DIR)
        const proxies = this.proxyPrefixes.trim().split(/\s+/).filter(Boolean)
        await fs.writeFile(FILE, JSON.stringify({ channel: this.channel, proxies }))
        if (showStatus) this.status = '已保存'
      } catch (e) { this.status = '保存失败：' + (e && e.message ? e.message : e) }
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
 .component-settings-value { min-height:44px; margin:10px 0; padding:0 12px; border-radius:12px; background-color:@surface-container-high; color:@on-surface; font-size:14px; }
.component-settings-value text { color:@on-surface; font-size:12px; }
</style>

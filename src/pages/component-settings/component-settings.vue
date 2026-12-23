<template>
  <div class="app-page">
    <div class="app-topbar">
      <div class="icon-btn" @click="goBack"><image class="material-icon" src="/assets/icons/arrow_back.png" /></div>
      <text class="app-title">组件源设置</text>
      <div class="top-spacer"></div>
      <div class="icon-btn" @click="openNotifications"><image class="material-icon" src="/assets/icons/history.png" /></div>
    </div>
    <div class="miuix-card component-settings-card">
      <text class="section-heading">下载源</text>
      <text class="setting-description">设置 GitHub Release 下载代理前缀。留空时直接连接 GitHub。</text>
      <input class="component-settings-value" v-model="proxyPrefix" placeholder="https://ghproxy.net/" />
      <div class="file-operation-button" @click="saveProxy"><text class="file-operation-label">保存设置</text></div>
      <text v-if="status" class="setting-description">{{ status }}</text>
    </div>
  </div>
</template>
<script>
import { fs } from '../../utils/FileSystem/FileSystem.js'
const DIR = '/userdisk/HyperFile_Data/components'
const FILE = DIR + '/settings.json'
export default {
  name: 'component-settings',
  data() { return { proxyPrefix: '', status: '' } },
  created() { this.load() },
  methods: {
    async load() {
      try {
        const value = JSON.parse(String(await fs.readFile(FILE) || '{}'))
        this.proxyPrefix = String(value.proxyPrefix || '')
      } catch (e) { this.proxyPrefix = '' }
    },
    async saveProxy() {
      try {
        await fs.mkdir(DIR)
        await fs.writeFile(FILE, JSON.stringify({ proxyPrefix: this.proxyPrefix.trim() }))
        this.status = '组件下载源已保存'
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
 .component-settings-value { min-height:44px; margin:10px 0; padding:0 12px; border-radius:12px; background-color:@surface-container-high; color:@on-surface; font-size:14px; }
.component-settings-value text { color:@on-surface; font-size:12px; }
</style>

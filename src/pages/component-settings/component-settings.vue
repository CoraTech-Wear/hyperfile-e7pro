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
      <input class="component-settings-value component-settings-input" :value="proxyPrefix" @input="onProxyPrefixInput" placeholder="输入 GitHub Release 代理前缀" maxlength="512" />
      <div class="file-operation-button" @click="saveProxy"><text class="file-operation-label">保存设置</text></div>
      <text v-if="status" class="setting-description">{{ status }}</text>
    </div>
  </div>
</template>
<script>
import { fs } from '../../utils/FileSystem/FileSystem.js'
const DIR = '/userdisk/HyperApps_Root/config/org.coratech.hyperfile'
const FILE = DIR + '/component-settings.json'
const LEGACY_FILE = '/userdisk/HyperFile_Data/components/settings.json'
function readInputValue(event, fallback) {
  if (typeof event === 'string') return event
  if (event && typeof event.value === 'string') return event.value
  if (event && event.detail && typeof event.detail.value === 'string') return event.detail.value
  if (event && event.target && typeof event.target.value === 'string') return event.target.value
  return fallback == null ? '' : String(fallback)
}
export default {
  name: 'component-settings',
  data() { return { proxyPrefix: '', status: '' } },
  created() { this.load() },
  methods: {
    async load() {
      let value = {}
      try { value = JSON.parse(String(await fs.readFile(FILE) || '{}')) || {} } catch (e) {}
      if (!value.proxyPrefix) {
        try { value = JSON.parse(String(await fs.readFile(LEGACY_FILE) || '{}')) || value } catch (e) {}
      }
      this.proxyPrefix = String(value.proxyPrefix || '')
    },
    onProxyPrefixInput(event) { this.proxyPrefix = readInputValue(event, this.proxyPrefix) },
    async saveProxy() {
      const inputValue = String(this.proxyPrefix == null ? '' : this.proxyPrefix).trim()
      try {
        await fs.mkdir('/userdisk/HyperApps_Root')
        await fs.mkdir(DIR)
        const payload = JSON.stringify({ proxyPrefix: inputValue })
        await fs.writeFile(FILE, payload)
        const saved = JSON.parse(String(await fs.readFile(FILE) || '{}'))
        if (String(saved.proxyPrefix || '') !== inputValue) throw new Error('写入后校验不一致')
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
  .component-settings-value { min-height:44px; margin:10px 0; padding:0 16px; border-radius:16px; background-color:@secondary-container; color:@on-surface; font-size:14px; justify-content:center; }
.component-settings-input { color:@on-surface; font-size:14px; }
.component-settings-input-value { color:@on-surface; font-size:14px; }
.component-settings-input-placeholder { color:@on-surface-variant; font-size:14px; }
.component-settings-value text { color:@on-surface; font-size:12px; }
</style>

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
      <div class="component-settings-value component-settings-input" @click="editProxyPrefix"><text :class="proxyPrefix ? 'component-settings-input-value' : 'component-settings-input-placeholder'">{{ proxyPrefix || '点击输入代理地址' }}</text></div>
      <div class="file-operation-button" @click="saveProxy"><text class="file-operation-label">保存设置</text></div>
      <text v-if="status" class="setting-description">{{ status }}</text>
    </div>
  </div>
</template>
<script>
import { fs } from '../../utils/FileSystem/FileSystem.js'
import { beginTextEdit } from '../../utils/FalconTextInput.js'
const DIR = '/userdisk/HyperApps_Root/config/org.coratech.hyperfile'
const FILE = DIR + '/component-settings.json'
const LEGACY_FILE = '/userdisk/HyperFile_Data/components/settings.json'
export default {
  name: 'component-settings',
  data() { return { proxyPrefix: '', status: '', inputSession: null } },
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
    closeInputSession() {
      const session = this.inputSession
      this.inputSession = null
      if (session && typeof session.close === 'function') {
        try { session.close() } catch (e) {}
      }
    },
    async editProxyPrefix() {
      this.closeInputSession()
      try {
        const session = await beginTextEdit({
          text: this.proxyPrefix,
          placeholder: '输入 GitHub Release 代理前缀',
          placeholderColor: '#878A99',
          autofocus: true,
          maxlength: 512,
          showCursor: true,
          inputType: 'EnUSPreferred',
          multiLinesEditVisible: false,
          confirmButtonDisabledOnTextEmpty: false,
          enterButtonText: '完成'
        }, (value, error) => {
          this.inputSession = null
          if (error) {
            this.status = '输入失败：' + (error.message || error)
            return
          }
          if (value !== null && value !== undefined) this.proxyPrefix = String(value)
        })
        this.inputSession = session
      } catch (e) {
        this.status = '无法打开系统输入法：' + (e && e.message ? e.message : e)
      }
    },
    async saveProxy() {
      try {
        await fs.mkdir('/userdisk/HyperApps_Root')
        await fs.mkdir(DIR)
        const payload = JSON.stringify({ proxyPrefix: this.proxyPrefix.trim() })
        await fs.writeFile(FILE, payload)
        const saved = JSON.parse(String(await fs.readFile(FILE) || '{}'))
        if (String(saved.proxyPrefix || '') !== this.proxyPrefix.trim()) throw new Error('写入后校验不一致')
        this.status = '组件下载源已保存'
      } catch (e) { this.status = '保存失败：' + (e && e.message ? e.message : e) }
    },
    onDestroy() { this.closeInputSession() },
    openNotifications() { $falcon.navTo('notifications') },
    goBack() { this.$page.finish() }
  }
}
</script>
<style lang="less">
@import '../../styles/material.less';
 .component-settings-card { width:auto; margin:12px; padding:16px; border-radius:16px; background-color:@surface-container; }
  .component-settings-value { min-height:44px; margin:10px 0; padding:0 16px; border-radius:16px; background-color:@secondary-container; color:@on-surface; font-size:14px; justify-content:center; }
.component-settings-input-value { color:@on-surface; font-size:14px; }
.component-settings-input-placeholder { color:@on-surface-variant; font-size:14px; }
.component-settings-value text { color:@on-surface; font-size:12px; }
</style>

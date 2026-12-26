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
      <div class="component-settings-value component-settings-input" @click="editProxyPrefixes"><text :class="proxyPrefixes ? 'component-settings-input-value' : 'component-settings-input-placeholder'">{{ proxyPrefixes || '点击输入下载源，多个地址用空格分隔' }}</text></div>
      <div class="file-operation-button" @click="save(true)"><text class="file-operation-label">保存下载源</text></div>
      <text v-if="status" class="setting-description">{{ status }}</text>
    </div>
  </div>
</template>
<script>
import { fs } from '../../utils/FileSystem/FileSystem.js'
import { beginTextEdit } from '../../utils/FalconTextInput.js'
const DIR = '/userdisk/HyperApps_Root/config/org.coratech.hyperfile'
const FILE = DIR + '/apps-gallery.json'
const OLD_APP = '/userdisk/HyperFile_Data/apps/settings.json'
const OLD_COMPONENT = '/userdisk/HyperFile_Data/components/settings.json'
export default {
  name: 'app-store-settings',
  data() { return { channel: 'release', proxyPrefixes: '', status: '', inputSession: null } },
  onDestroy() { this.closeInputSession() },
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
      // Provide a working default so users do not need the system IME to configure downloads.
      if (!this.proxyPrefixes) this.proxyPrefixes = 'https://gh-proxy.com https://ghfast.top'
      await this.save(false)
    },
    closeInputSession() {
      const session = this.inputSession
      this.inputSession = null
      if (session && typeof session.close === 'function') {
        try { session.close() } catch (e) {}
      }
    },
    async editProxyPrefixes() {
      this.closeInputSession()
      try {
        const session = await beginTextEdit({
          text: this.proxyPrefixes,
          placeholder: '输入下载源，多个地址以空格分隔',
          placeholderColor: '#878A99',
          autofocus: true,
          maxlength: 1024,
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
          if (value !== null && value !== undefined) this.proxyPrefixes = String(value)
        })
        this.inputSession = session
      } catch (e) {
        this.status = '无法打开系统输入法：' + (e && e.message ? e.message : e)
      }
    },
    async setChannel(value) {
      this.channel = value === 'dev' ? 'dev' : 'release'
      await this.save(true)
    },
    async save(showStatus) {
      try {
        // Explicitly create both levels for firmware variants where mkdir is not recursive.
        const root = '/userdisk/HyperApps_Root'
        const rootResult = await fs.mkdir(root)
        if (rootResult === false && !(await fs.exists(root))) {
          throw new Error('无法创建配置根目录：' + root)
        }
        const dirResult = await fs.mkdir(DIR)
        if (dirResult === false && !(await fs.exists(DIR))) {
          throw new Error('无法创建配置目录：' + DIR)
        }
        const proxies = String(this.proxyPrefixes || '').trim().split(/\s+/).filter(Boolean)
        const payload = JSON.stringify({ channel: this.channel, proxies })
        await fs.writeFile(FILE, payload)

        // Read back to avoid reporting success when the runtime silently failed to write.
        const saved = JSON.parse(String(await fs.readFile(FILE) || '{}'))
        const savedProxies = Array.isArray(saved.proxies) ? saved.proxies : []
        if (saved.channel !== this.channel || savedProxies.join(' ') !== proxies.join(' ')) {
          throw new Error('写入后校验不一致')
        }
        if (showStatus) this.status = '已保存 ' + proxies.length + ' 个下载源'
      } catch (e) {
        this.status = '保存失败：' + (e && e.message ? e.message : String(e))
      }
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
  .component-settings-value { min-height:44px; margin:10px 0; padding:0 16px; border-radius:16px; background-color:@secondary-container; color:@on-surface; font-size:14px; justify-content:center; }
.component-settings-input-value { color:@on-surface; font-size:14px; }
.component-settings-input-placeholder { color:@on-surface-variant; font-size:14px; }
.component-settings-value text { color:@on-surface; font-size:12px; }
</style>

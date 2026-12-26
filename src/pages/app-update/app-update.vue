<template>
  <div class="app-page">
    <div class="app-topbar">
      <div class="icon-btn" @click="goBack"><image class="material-icon" src="/assets/icons/arrow_back.png" /></div>
      <text class="app-title">HyperApps 更新</text>
      <div class="top-spacer"></div>
      <div class="icon-btn" @click="openNotifications"><image class="material-icon" src="/assets/icons/history.png" /></div>
      <div class="icon-btn" @click="openSettings"><image class="material-icon" src="/assets/icons/settings.png" /></div>
    </div>
    <scroller class="update-info-scroll" scroll-direction="vertical" show-scrollbar="false">
      <div class="miuix-card app-update-card">
        <text class="section-heading">{{ manifest ? (manifest.name || 'HyperApps') + ' · ' + (manifest.version || '未知版本') : 'HyperApps' }}</text>
        <text class="app-update-state">{{ status === 'installing' ? '正在安装…' : (status === 'checking' ? '正在检查…' : (status === 'available' ? '发现更新' : (status === 'current' ? '已是最新版本' : (status === 'error' ? '检查失败' : '未检查')))) }}</text>
        <text class="setting-description">E7 Pro 专用更新通道 · E7PRO-CHANNEL</text>
        <text class="setting-description">当前版本：{{ build.version }}</text>
        <text v-if="manifest" class="setting-description">最新版本：{{ manifest.version }}</text>
        <text v-if="status === 'error' && message" class="setting-description">{{ message }}</text>
        <div class="primary-action" v-if="status === 'available' && !installing" @click="installUpdate"><text class="primary-action-label">下载并安装</text></div>
        <div class="file-operation-button" v-else-if="status === 'error' || status === 'idle'" @click="checkUpdate"><text class="file-operation-label">重新检查</text></div>
      </div>
    </scroller>
  </div>
</template>
<script>
import { fs } from '../../utils/FileSystem/FileSystem.js'
import BuildInfo from '../../utils/BuildInfo.js'
import { addNotification, updateNotification, completeNotification } from '../../utils/Notifications.js'
const APP_ID = '8026111800000002'
const DIR = '/userdisk/HyperFile_Data/updates'
const DATA_DIR = '/userdisk/HyperFile_Data'
export default {
  name: 'app-update',
  data() {
    return {
      build: { version: BuildInfo.version || '0.1.0', commit: BuildInfo.commit || 'local' },
      channel: 'e7pro', status: 'idle', manifest: null, message: '',
      checking: false, installing: false, proxyPrefix: '',
      checkAgain: false, activeChannel: '', checkedChannel: ''
    }
  },
  created() { this.loadSettings().then(() => this.checkUpdate()) },
  onShow() {
    this.loadSettings().then(() => {
      if (this.channel !== this.activeChannel || (!this.checking && this.checkedChannel !== this.channel)) {
        this.checkUpdate()
      }
    })
  },
  methods: {
    shellQuote(value) { return "'" + String(value).replace(/'/g, "'\\''") + "'" },
    async getNative() { const m = await import('hyperfile_local_ops'); return m.default || m },
    async loadSettings() {
      try {
        this.channel = 'e7pro'
      } catch (e) { this.channel = 'stable' }
      try {
        const value = JSON.parse(String(await fs.readFile(DATA_DIR + '/components/settings.json') || '{}'))
        this.proxyPrefix = String(value.proxyPrefix || '')
      } catch (e) { this.proxyPrefix = '' }
    },
    assetUrl(url) { const prefix = String(this.proxyPrefix || '').trim(); return prefix ? prefix.replace(/\/+$/, '') + '/' + url : url },
    async runScript(script, timeoutMs) {
      await fs.mkdir(DIR)
      const path = DIR + '/update-task.sh'
      await fs.writeFile(path, script)
      const native = await this.getNative()
      const task = await native.runScript(path)
      const deadline = Date.now() + (timeoutMs || 180000)
      while (Date.now() < deadline) {
        const result = await native.taskStatus(task.taskId)
        if (!result.running) {
          if (Number(result.exitCode) !== 0) throw new Error(String(result.output || '任务执行失败'))
          return result
        }
        await new Promise(resolve => setTimeout(resolve, 500))
      }
      throw new Error('任务超时')
    },
    async download(url, output, timeout) {
      const native = await this.getNative()
      const ca = await native.ensureCaBundle()
      const command = 'curl --cacert ' + this.shellQuote(ca) + ' --fail --location --silent --show-error --retry 2 --connect-timeout 15 --max-time ' + timeout + ' --proto "=https" --tlsv1.2 --output ' + this.shellQuote(output) + ' '
      const primary = this.assetUrl(url)
      let script = '#!/bin/sh\nset -eu\n'
      if (primary !== url) script += 'if ! ' + command + this.shellQuote(primary) + '; then\n  ' + command + this.shellQuote(url) + '\nfi\n'
      else script += command + this.shellQuote(url) + '\n'
      await this.runScript(script, timeout * 1000 + 30000)
    },
    async checkUpdate() {
      if (this.checking) {
        if (this.channel !== this.activeChannel) this.checkAgain = true
        return
      }
      this.checking = true
      try {
        do {
          this.checkAgain = false
          await this.loadSettings()
          const channel = this.channel
          this.activeChannel = channel
          this.status = 'checking'
          try {
            await fs.mkdir(DIR)
            const tag = 'E7PRO-CHANNEL'
            const url = 'https://github.com/CoraTech-Wear/hyperfile-e7pro/releases/download/' + tag + '/release-manifest-e7pro.json'
            const path = DIR + '/release-manifest-page.json'
            await this.download(url, path, 60)
            const value = JSON.parse(String(await fs.readFile(path) || '{}'))
            if (String(value.appid || '') !== APP_ID || !value.commit || value.channel !== 'e7pro' || value.target !== 'e7pro' || value.libc !== 'uclibc-ng' || value.asset !== 'HyperFile-E7Pro.amr') throw new Error('E7 Pro 更新清单无效或目标平台不匹配')
            if (this.checkAgain || this.channel !== channel) continue
            this.manifest = value
            const local = String(this.build.commit || '').toLowerCase()
            const remote = String(value.commit || '').toLowerCase()
            this.status = local && (remote === local || remote.indexOf(local) === 0) ? 'current' : 'available'
            this.message = ''
            this.checkedChannel = channel
          } catch (e) {
            if (this.checkAgain || this.channel !== channel) continue
            this.status = 'error'
            this.message = '更新检查失败：' + (e && e.message ? e.message : e)
            this.checkedChannel = channel
          }
        } while (this.checkAgain || this.channel !== this.activeChannel)
      } finally { this.checking = false }
    },
    async installUpdate() {
      if (this.installing || !this.manifest) return
      this.installing = true
      let notice = null
      try {
        notice = await addNotification({ title: 'HyperApps 更新', message: '正在准备下载更新文件…', progress: 5 })
        const tag = 'E7PRO-CHANNEL'
        const base = 'https://github.com/CoraTech-Wear/hyperfile-e7pro/releases/download/' + tag + '/'
        const names = ['release-manifest-e7pro.json', 'HyperFile-E7Pro.amr', 'SHA256SUMS-E7PRO']
        const outputs = [DIR + '/release-manifest-e7pro.json', DIR + '/HyperFile-E7Pro.amr', DIR + '/SHA256SUMS-E7PRO']
        for (let i = 0; i < names.length; i++) {
          await updateNotification(notice, { message: '正在下载 ' + names[i] + '（' + (i + 1) + '/3）', progress: 8 + i * 22 })
          await this.download(base + names[i], outputs[i], 300)
          await updateNotification(notice, { progress: 12 + (i + 1) * 22 })
        }
        await updateNotification(notice, { message: '正在校验更新包…', progress: 78 })
        const check = '#!/bin/sh\nset -eu\ncd ' + this.shellQuote(DIR) + '\nsha256sum -c SHA256SUMS-E7PRO\n'
        await this.runScript(check, 90000)
        const value = JSON.parse(String(await fs.readFile(outputs[0]) || '{}'))
        if (String(value.appid || '') !== APP_ID || String(value.commit || '') !== String(this.manifest.commit || '') || value.asset !== 'HyperFile-E7Pro.amr' || value.channel !== 'e7pro' || value.target !== 'e7pro' || value.libc !== 'uclibc-ng') throw new Error('E7 Pro 更新包与清单不匹配')
        await updateNotification(notice, { message: '校验通过，正在启动自更新器…', progress: 90 })
        const native = await this.getNative()
        const task = await native.updateAmr(outputs[1])
        await completeNotification(notice, '自更新器已启动')
        this.message = ''
        this.status = 'installing'
      } catch (e) {
        this.message = '更新失败：' + (e && e.message ? e.message : e)
        this.status = 'error'
        if (notice) await completeNotification(notice, this.message, true)
      } finally { this.installing = false }
    },
    openNotifications() { $falcon.navTo('notifications') },
    openSettings() { $falcon.navTo('app-update-settings') },
    goBack() { this.$page.finish() }
  }
}
</script>
<style lang="less">
@import '../../styles/material.less';
.update-info-scroll { flex:1; padding:12px 16px; }
 .app-update-card { margin:0 0 12px; padding:16px; border-radius:16px; background-color:@surface-container; }
.app-update-state { margin:8px 0; color:@primary; font-size:13px; font-weight:bold; }
</style>

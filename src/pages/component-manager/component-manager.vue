<template>
  <div class="component-manager-page">
    <div class="component-manager-header">
      <div class="component-back" @click="goBack"><image class="component-settings-icon" src="/assets/icons/arrow_back.png" /></div>
      <text class="component-title">组件管理</text>
      <div class="component-refresh" @click="refresh"><text>刷新</text></div>
      <div class="component-notification" @click="openSettings"><image class="component-settings-icon" src="/assets/icons/settings.png" /></div>
      <div class="component-notification" @click="openNotifications"><image class="component-settings-icon" src="/assets/icons/history.png" /></div>
    </div>
    <scroller class="component-list" scroll-direction="vertical" show-scrollbar="false">
      <text v-if="loading" class="component-empty">正在获取组件…</text>
      <text v-else-if="error" class="component-error">{{ error }}</text>
      <text v-else-if="releases.length === 0" class="component-empty">当前通道暂无可用组件</text>
      <div class="component-card" v-for="release in releases" :key="release.component.id">
        <div class="component-card-main">
          <div class="component-card-copy">
            <text class="component-name">{{ release.component.name }}</text>
            <text class="component-version">{{ release.tag_name }}</text>
            <text class="component-date">{{ release.updateState === 'available' ? '发现新版本' : (release.updateState === 'current' ? '已是最新版本' : (release.updateState === 'unknown' && release.installed ? '已安装' : '')) }}</text>
            <text class="component-description">{{ release.component.description || '' }}</text>
          </div>
          <div class="component-actions">
            <text v-if="release.installed" class="component-installed">已安装</text>
            <div v-if="release.installed" class="component-uninstall" @click="uninstallInstalled(release)">
              <text class="component-uninstall-label">卸载</text>
            </div>
            <div class="component-install" :class="installingId === release.component.id || !release.channelAvailable ? 'component-install-disabled' : ''" @click="release.channelAvailable && installRelease(release)">
              <text class="component-install-label">{{ installingId === release.component.id ? '处理中…' : (!release.channelAvailable ? '暂无版本' : (release.installed ? '更新' : '安装')) }}</text>
            </div>
          </div>
        </div>
      </div>
      <div class="component-status" v-if="status"><text class="component-status-text">{{ status }}</text></div>
    </scroller>
  </div>
</template>

<script>
import { fs } from '../../utils/FileSystem/FileSystem.js'
import { addNotification, updateNotification, completeNotification } from '../../utils/Notifications.js'

const DATA_DIR = '/userdisk/HyperFile_Data/components'
const SETTINGS_FILE = DATA_DIR + '/settings.json'
const REGISTRY_FILE = DATA_DIR + '/registry.json'
const TASK_SCRIPT = DATA_DIR + '/component-manager-task.sh'
const RAW_BASE = 'https://raw.githubusercontent.com/yizigezi/hyperfile/'

export default {
  name: 'component-manager',
  data() {
    return {
      releases: [],
      loading: false,
      error: '',
      status: '',
      proxyPrefix: '',
      installingId: null,
      updateChannel: 'stable'
    }
  },
  methods: {
    onShow() { if (!this.loading) this.loadSettings().then(() => this.refresh()) },
    async onLoad() { await this.loadSettings(); await this.refresh() },
    async getNative() {
      const module = await import('hyperfile_local_ops')
      return module.default || module
    },
    async loadSettings() {
      try {
        const raw = await fs.readFile(SETTINGS_FILE)
        const settings = JSON.parse(String(raw || '{}'))
        this.proxyPrefix = String(settings.proxyPrefix || '')
      } catch (e) { this.proxyPrefix = '' }
      try {
        const raw = await fs.readFile('/userdisk/HyperFile_Data/update-settings.json')
        const settings = JSON.parse(String(raw || '{}'))
        this.updateChannel = settings.channel === 'dev' ? 'dev' : 'stable'
      } catch (e) { this.updateChannel = 'stable' }
    },
    shellQuote(value) { return "'" + String(value).replace(/'/g, "'\\''") + "'" },
    async runScript(script, timeoutMs) {
      await fs.mkdir(DATA_DIR)
      await fs.writeFile(TASK_SCRIPT, script)
      const native = await this.getNative()
      const task = await native.runScript(TASK_SCRIPT)
      const deadline = Date.now() + (timeoutMs || 180000)
      while (Date.now() < deadline) {
        const result = await native.taskStatus(task.taskId)
        if (!result.running) {
          if (Number(result.exitCode) !== 0) throw new Error(String(result.output || '任务执行失败'))
          return result.output || ''
        }
        await new Promise(resolve => setTimeout(resolve, 500))
      }
      throw new Error('任务超时')
    },
    async getCurlCaOption() {
      const native = await this.getNative()
      return '--cacert ' + this.shellQuote(await native.ensureCaBundle())
    },
    assetUrl(url) {
      const prefix = String(this.proxyPrefix || '').trim()
      return prefix ? prefix.replace(/\/+$/, '') + '/' + String(url) : url
    },
    async download(url, outputPath, timeoutMs) {
      const primary = this.assetUrl(url)
      const ca = await this.getCurlCaOption()
      const command = 'curl ' + ca + ' --fail --location --silent --show-error --retry 2 --connect-timeout 15 --max-time ' + Math.ceil((timeoutMs || 180000) / 1000) + ' --proto "=https" --tlsv1.2 --output ' + this.shellQuote(outputPath) + ' '
      let script = '#!/bin/sh\nset -eu\n'
      if (primary !== url) script += 'if ! ' + command + this.shellQuote(primary) + '; then\n  ' + command + this.shellQuote(url) + '\nfi\n'
      else script += command + this.shellQuote(url) + '\n'
      await this.runScript(script, timeoutMs || 210000)
    },
    recordPath(component) {
      return DATA_DIR + '/' + String(component.id).replace(/[^a-zA-Z0-9_-]/g, '_') + '.json'
    },
    async readInstalledRecord(component) {
      try { return JSON.parse(String(await fs.readFile(this.recordPath(component)) || '{}')) || {} }
      catch (e) { return {} }
    },
    async resolvePackageAsset(component, registryRef) {
      if (component.packageAsset) return String(component.packageAsset)
      if (!component.directory) return ''
      const metadataPath = DATA_DIR + '/component-' + String(component.id).replace(/[^a-zA-Z0-9_-]/g, '_') + '.json'
      await this.download(RAW_BASE + registryRef + '/' + component.directory + '/component.json', metadataPath, 90000)
      const metadata = JSON.parse(String(await fs.readFile(metadataPath) || '{}'))
      return String(metadata.package && metadata.package.asset || '')
    },
    async refresh() {
      this.loading = true
      this.error = ''
      try {
        const registryRef = 'feature/hyperapps-runtime'
        await this.download(RAW_BASE + registryRef + '/components/registry.json?ts=' + Date.now(), REGISTRY_FILE, 120000)
        const registry = JSON.parse(String(await fs.readFile(REGISTRY_FILE) || '{}'))
        if (!Array.isArray(registry.components)) throw new Error('组件注册表格式无效')
        const native = await this.getNative()
        const apps = await native.listApps()
        const appIds = (Array.isArray(apps) ? apps : []).map(app => String(app.appid || app.appId || ''))
        const items = []
        for (const component of registry.components) {
          const tag = this.updateChannel === 'dev' ? component.latestDevTag : component.latestStableTag
          if (!component.id || !component.appId) continue
          const packageAsset = await this.resolvePackageAsset(component, registryRef)
          if (!packageAsset) continue
          component.packageAsset = packageAsset
          const installed = appIds.indexOf(String(component.appId)) >= 0
          const record = await this.readInstalledRecord(component)
          const latestCommit = String(this.updateChannel === 'dev' ? component.latestDevCommit || '' : component.latestStableCommit || '').toLowerCase()
          items.push({
            component,
            installed,
            id: tag || '',
            tag_name: tag || (this.updateChannel === 'stable' && component.latestDevTag ? '仅开发版可用' : '暂无版本'),
            channelAvailable: !!tag,
            commit: latestCommit,
            updateState: !installed ? 'not-installed' : (!record.commit || !latestCommit ? 'unknown' : (String(record.commit).toLowerCase() === latestCommit ? 'current' : 'available')),
            published_at: component.updatedAt || '',
            assets: tag ? [component.packageAsset, 'release-manifest.json', 'SHA256SUMS'].map(name => ({
              name,
              browser_download_url: 'https://github.com/yizigezi/hyperfile/releases/download/' + encodeURIComponent(tag) + '/' + name
            })) : []
          })
        }
        this.releases = items
        if (!items.length) this.status = '当前通道暂无可用组件'
      } catch (e) {
        this.error = '读取组件列表失败：' + (e && e.message ? e.message : e)
      } finally { this.loading = false }
    },
    async uninstallInstalled(release) {
      const component = release && release.component
      if (!component || !release.installed || this.installingId) return
      this.installingId = component.id
      try {
        const native = await this.getNative()
        const task = await native.uninstallApp(String(component.appId))
        await this.waitTask(native, task.taskId, 180000)
        try { await fs.rm(this.recordPath(component)) } catch (e) {}
        this.showStatus(component.name + '已卸载')
        await this.refresh()
      } catch (e) {
        this.error = '卸载失败：' + (e && e.message ? e.message : e)
      } finally { this.installingId = null }
    },
    async installRelease(release) {
      let noticeId = null
      if (!release || this.installingId) return
      const component = release.component
      const assets = release.assets || []
      const findAsset = name => assets.find(asset => asset.name === name)
      const packageAsset = findAsset(component.packageAsset)
      const manifestAsset = findAsset('release-manifest.json')
      const sums = findAsset('SHA256SUMS')
      if (!packageAsset || !manifestAsset || !sums) {
        this.error = component.name + ' Release 缺少安装包或校验文件'
        return
      }
      this.installingId = component.id
      this.error = ''
      this.status = '正在安装 ' + component.name + '…'
      try {
        noticeId = await addNotification({ title: '安装' + component.name, message: '正在准备下载…', progress: 5 })
        const packagePath = DATA_DIR + '/' + component.packageAsset
        const manifestPath = DATA_DIR + '/release-manifest.json'
        const sumsPath = DATA_DIR + '/SHA256SUMS'
        const files = [
          { url: manifestAsset.browser_download_url, path: manifestPath, name: 'release-manifest.json' },
          { url: packageAsset.browser_download_url, path: packagePath, name: component.packageAsset },
          { url: sums.browser_download_url, path: sumsPath, name: 'SHA256SUMS' }
        ]
        for (let i = 0; i < files.length; i++) {
          await updateNotification(noticeId, { message: '正在下载 ' + files[i].name, progress: 8 + i * 22 })
          await this.download(files[i].url, files[i].path, 210000)
          await updateNotification(noticeId, { progress: 12 + (i + 1) * 22 })
        }
        await updateNotification(noticeId, { message: '正在校验 SHA256…', progress: 82 })
        await this.runScript('#!/bin/sh\nset -eu\ncd ' + this.shellQuote(DATA_DIR) + '\nsha256sum -c SHA256SUMS\n', 90000)
        const manifest = JSON.parse(String(await fs.readFile(manifestPath) || '{}'))
        if (manifest.id !== component.id || String(manifest.appId) !== String(component.appId) ||
            manifest.channel !== this.updateChannel ||
            (release.commit && String(manifest.build && manifest.build.commit || '').toLowerCase() !== release.commit)) {
          throw new Error('组件身份或版本不匹配，已拒绝安装')
        }
        const platforms = manifest.platform || manifest.platforms
        const architectures = manifest.architecture || manifest.architectures
        if (!Array.isArray(platforms) || platforms.indexOf('youdao-x5') < 0 ||
            !Array.isArray(architectures) || architectures.indexOf('armv7hf') < 0) {
          throw new Error('组件不适用于当前设备')
        }
        await updateNotification(noticeId, { message: '校验通过，正在调用系统安装器…', progress: 92 })
        const native = await this.getNative()
        const task = await native.installAmr(packagePath)
        await this.waitTask(native, task.taskId, 300000)
        await fs.writeFile(this.recordPath(component), JSON.stringify({
          id: component.id, appId: String(component.appId), channel: this.updateChannel,
          commit: release.commit, tag: release.tag_name, installedAt: new Date().toISOString()
        }))
        await completeNotification(noticeId, component.name + '安装完成')
        this.showStatus(component.name + '安装完成')
        await this.refresh()
      } catch (e) {
        this.error = '安装失败：' + (e && e.message ? e.message : e)
        if (noticeId) await completeNotification(noticeId, this.error, true)
      } finally { this.installingId = null }
    },
    async waitTask(native, taskId, timeoutMs) {
      const deadline = Date.now() + timeoutMs
      while (Date.now() < deadline) {
        const result = await native.taskStatus(taskId)
        if (!result.running) {
          if (Number(result.exitCode) !== 0) throw new Error(String(result.output || '系统安装器执行失败'))
          return result
        }
        await new Promise(resolve => setTimeout(resolve, 500))
      }
      throw new Error('系统安装任务超时')
    },
    showStatus(message) { this.status = message },
    openSettings() { $falcon.navTo('component-settings') },
    openNotifications() { $falcon.navTo('notifications') },
    goBack() { this.$page.finish() }
  }
}
</script>

<style lang="less">
@import '../../styles/material.less';
.component-manager-page { width:100%; height:100%; background-color:@surface; flex-direction:column; }
 .component-manager-header { height:56px; min-height:56px; flex-direction:row; align-items:center; padding-left:12px; padding-right:12px; }
.component-back { width:48px; height:42px; justify-content:center; }
.component-settings-icon { width:24px; height:24px; }
.component-title { flex:1; color:@on-surface; font-size:19px; font-weight:bold; }
.component-notification { width:42px; height:40px; margin-left:8px; align-items:center; justify-content:center; }
  .component-refresh { width:64px; height:40px; align-items:center; justify-content:center; background-color:@surface-container-high; border-radius:16px; }
.component-refresh text { color:@on-surface; font-size:13px; }
.component-list { flex:1; width:100%; padding:12px 16px; }
 .component-card { margin-bottom:10px; padding:14px; border-radius:16px; background-color:@surface-container; }
 .component-card-main { flex-direction:column; align-items:stretch; }
.component-card-copy { flex:1; }
.component-name { color:@on-surface; font-size:16px; font-weight:bold; }
.component-version { margin-top:4px; color:@primary; font-size:12px; }
.component-description { margin-top:4px; color:@on-surface-variant; font-size:12px; }
.component-date { margin-top:5px; color:@outline; font-size:10px; }
 .component-actions { flex-direction:row; align-items:center; justify-content:flex-end; margin-left:0; margin-top:10px; }
.component-installed { color:@primary; font-size:11px; }
  .component-uninstall { min-width:56px; height:40px; margin-left:8px; padding:0 10px; align-items:center; justify-content:center; border-radius:16px; background-color:@error-container; }
.component-uninstall-label { color:@on-error-container; font-size:11px; font-weight:bold; }
  .component-install { width:76px; height:40px; margin-left:8px; border-radius:16px; background-color:@primary; align-items:center; justify-content:center; }
.component-install-disabled { opacity:0.5; }
.component-install-label { color:@on-primary; font-size:12px; font-weight:bold; }
.component-empty { padding:24px; color:@on-surface-variant; font-size:13px; }
.component-error { padding:18px; color:@error; font-size:12px; }
.component-status { margin:6px 0; padding:10px 12px; border-radius:8px; background-color:@surface-container-high; }
.component-status-text { color:@on-surface; font-size:12px; }
</style>

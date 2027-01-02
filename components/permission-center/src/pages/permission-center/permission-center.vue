<template>
  <div class="permission-app">
    <div class="topbar">
      <div class="back" @click="goBack">‹</div>
      <text class="title">权限管理</text>
      <text class="prototype">UI 原型</text>
    </div>

    <div class="tabs">
      <div :class="tab === 'requests' ? 'tab active' : 'tab'" @click="tab = 'requests'">授权请求</div>
      <div :class="tab === 'apps' ? 'tab active' : 'tab'" @click="tab = 'apps'">应用权限</div>
    </div>

    <scroller class="content" scroll-direction="vertical" show-scrollbar="false">
      <div v-if="tab === 'requests'">
        <div class="section-head">
          <text class="section-title">待处理请求</text>
          <text class="count">{{ pendingCount }} 项</text>
        </div>
        <div v-if="pending.length === 0" class="empty">
          <text class="empty-title">没有待处理请求</text>
          <text class="muted">新的应用权限请求会显示在这里。</text>
        </div>
        <div v-for="request in pending" :key="request.id" class="request-card">
          <div class="app-row">
            <div class="app-icon">A</div>
            <div class="app-info">
              <text class="app-name">{{ request.app }}</text>
              <text class="app-id">{{ request.appId }}</text>
            </div>
            <text class="pending-tag">等待授权</text>
          </div>
          <text class="request-title">请求访问：{{ request.permission }}</text>
          <text class="muted request-reason">{{ request.reason }}</text>
          <div class="scope-note">授权范围：{{ request.scope }}</div>
          <div class="actions">
            <div class="action secondary" @click="deny(request)">拒绝</div>
            <div class="action primary" @click="allow(request, 'once')">仅本次允许</div>
            <div class="action primary strong" @click="allow(request, 'always')">允许</div>
          </div>
        </div>
        <div class="demo-note">演示数据：当前按钮只改变本页面状态，不会授予设备真实权限。</div>
      </div>

      <div v-else>
        <div class="section-head">
          <text class="section-title">已安装应用</text>
          <text class="count">{{ apps.length }} 个应用</text>
        </div>
        <div v-for="app in apps" :key="app.id" class="app-card">
          <div class="app-row">
            <div class="app-icon">{{ app.icon }}</div>
            <div class="app-info">
              <text class="app-name">{{ app.name }}</text>
              <text class="app-id">{{ app.id }}</text>
            </div>
          </div>
          <div v-for="permission in app.permissions" :key="permission.name" class="permission-row">
            <div class="permission-info">
              <text class="permission-name">{{ permission.name }}</text>
              <text class="muted permission-desc">{{ permission.description }}</text>
            </div>
            <div class="permission-state">
              <text :class="permission.granted ? 'granted' : 'not-granted'">{{ permission.granted ? '已允许' : '未授权' }}</text>
              <div v-if="permission.granted" class="revoke" @click="revoke(app, permission)">撤销</div>
            </div>
          </div>
        </div>
        <div class="demo-note">演示数据：授权状态尚未连接 Runtime Permission Store。</div>
      </div>
    </scroller>

    <div v-if="toast" class="toast">{{ toast }}</div>
  </div>
</template>

<script>
export default {
  name: 'permission-center',
  data() {
    return {
      tab: 'requests',
      toast: '',
      pending: [
        {
          id: 'req-001',
          app: 'HyperReader',
          appId: 'org.coratech.hyperfile.reader',
          permission: '读取用户文件',
          reason: '用于打开你选择的 TXT、EPUB 和 UMD 文件。',
          scope: '用户选择的文件',
          permissionKey: 'file.read'
        },
        {
          id: 'req-002',
          app: 'HyperVideoPlayer',
          appId: 'org.coratech.hyperfile.videoplayer',
          permission: '音频输出',
          reason: '用于播放视频中的声音。',
          scope: '应用运行期间',
          permissionKey: 'audio.output'
        }
      ],
      apps: [
        {
          name: 'HyperReader',
          id: 'org.coratech.hyperfile.reader',
          icon: 'R',
          permissions: [
            { name: '读取用户文件', description: '访问用户主动选择的文件', granted: true },
            { name: '访问全部文件', description: '不在本原型中提供此权限', granted: false }
          ]
        },
        {
          name: 'HyperVideoPlayer',
          id: 'org.coratech.hyperfile.videoplayer',
          icon: 'V',
          permissions: [
            { name: '音频输出', description: '播放媒体音轨', granted: true },
            { name: '读取用户文件', description: '访问用户主动选择的视频文件', granted: false }
          ]
        }
      ]
    }
  },
  computed: {
    pendingCount() {
      return this.pending.length
    }
  },
  methods: {
    goBack() {
      this.$page.finish()
    },
    showToast(message) {
      this.toast = message
      this.$page.setTimeout(() => { this.toast = '' }, 2200)
    },
    deny(request) {
      this.pending = this.pending.filter(item => item.id !== request.id)
      this.showToast('已在原型中拒绝请求')
    },
    allow(request, mode) {
      this.pending = this.pending.filter(item => item.id !== request.id)
      this.showToast(mode === 'once' ? '已模拟本次允许' : '已模拟始终允许')
    },
    revoke(app, permission) {
      permission.granted = false
      this.showToast('已在原型中撤销授权')
    }
  }
}
</script>

<style lang="less">
.permission-app {
  width: 100%;
  height: 100%;
  display: flex;
  flex-direction: column;
  background: #101114;
  color: #f5f5f5;
  padding: 0 18px;
  box-sizing: border-box;
}
.topbar { height: 48px; min-height: 48px; display: flex; flex-direction: row; align-items: center; }
.back { width: 30px; color: #fff; font-size: 28px; }
.title { font-size: 19px; font-weight: bold; }
.prototype { margin-left: 10px; color: #9b9da5; font-size: 11px; }
.tabs { display: flex; flex-direction: row; height: 38px; border-bottom: 1px solid #30323a; }
.tab { padding: 0 16px; height: 38px; line-height: 38px; color: #9b9da5; font-size: 13px; }
.tab.active { color: #fff; border-bottom: 2px solid #8b9cff; }
.content { flex: 1; }
.section-head { display: flex; flex-direction: row; align-items: center; justify-content: space-between; padding: 15px 2px 9px; }
.section-title { font-size: 15px; font-weight: bold; }
.count { color: #9b9da5; font-size: 11px; }
.request-card, .app-card { background: #1b1d23; border: 1px solid #30323a; border-radius: 10px; padding: 13px; margin-bottom: 10px; }
.app-row { display: flex; flex-direction: row; align-items: center; }
.app-icon { width: 34px; height: 34px; line-height: 34px; text-align: center; border-radius: 8px; background: #34394c; color: #cbd2ff; font-size: 17px; font-weight: bold; }
.app-info { flex: 1; margin-left: 10px; display: flex; flex-direction: column; }
.app-name { color: #fff; font-size: 14px; font-weight: bold; }
.app-id { color: #8f929d; font-size: 10px; margin-top: 3px; }
.pending-tag { color: #e8c77b; font-size: 10px; }
.request-title { display: block; margin-top: 13px; font-size: 14px; font-weight: bold; }
.muted { color: #a1a4ae; font-size: 11px; }
.request-reason { display: block; margin-top: 6px; line-height: 17px; }
.scope-note { margin-top: 9px; color: #c3c6d0; background: #252832; border-radius: 6px; padding: 7px 9px; font-size: 11px; }
.actions { display: flex; flex-direction: row; justify-content: flex-end; margin-top: 12px; }
.action { padding: 8px 10px; border-radius: 6px; margin-left: 6px; font-size: 11px; text-align: center; }
.secondary { color: #e2e3e8; background: #30323a; }
.primary { color: #dce1ff; background: #303957; }
.strong { color: #fff; background: #5969b2; }
.empty { padding: 35px 10px; text-align: center; }
.empty-title { display: block; font-size: 14px; margin-bottom: 8px; }
.demo-note { color: #d2b979; background: #302b1d; border-radius: 7px; padding: 9px 10px; font-size: 10px; margin: 5px 0 14px; }
.permission-row { display: flex; flex-direction: row; align-items: center; border-top: 1px solid #30323a; padding: 10px 0; }
.permission-info { flex: 1; display: flex; flex-direction: column; }
.permission-name { color: #f2f2f5; font-size: 12px; }
.permission-desc { margin-top: 4px; }
.permission-state { display: flex; flex-direction: row; align-items: center; }
.granted { color: #9bd6ad; font-size: 10px; }
.not-granted { color: #a1a4ae; font-size: 10px; }
.revoke { margin-left: 10px; padding: 5px 8px; background: #3b292d; color: #f0a5a9; border-radius: 5px; font-size: 10px; }
.toast { position: absolute; bottom: 12px; left: 20%; width: 60%; background: #30323a; color: #fff; text-align: center; padding: 9px; border-radius: 7px; font-size: 11px; }
}
</style>

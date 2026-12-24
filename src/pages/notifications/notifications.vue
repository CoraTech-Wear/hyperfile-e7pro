<template>
  <div class="app-page">
    <div class="app-topbar">
      <div class="icon-btn" @click="goBack"><image class="material-icon" src="/assets/icons/arrow_back.png" /></div>
      <text class="app-title">通知</text>
      <div class="top-spacer"></div>
      <div class="icon-btn" @click="clearCompleted"><image class="material-icon" src="/assets/icons/close.png" /></div>
    </div>
    <scroller class="notification-list" scroll-direction="vertical" show-scrollbar="false">
      <text v-if="items.length === 0" class="empty-text">暂无通知</text>
      <div class="notification-card" v-for="item in items" :key="item.id">
        <div class="notification-heading">
          <text class="notification-title">{{ item.title }}</text>
          <text class="notification-state">{{ stateText(item.status) }}</text>
        </div>
        <text class="notification-message">{{ item.message }}</text>
        <div class="notification-track" v-if="item.status === 'active' && item.progress >= 0">
          <div class="notification-fill" :style="{ width: Math.max(0, Math.min(100, item.progress)) + '%' }"></div>
        </div>
        <div class="notification-footer">
          <text class="notification-percent">{{ item.status === 'active' ? (item.progress >= 0 ? item.progress + '%' : '进行中') : (item.status === 'failed' ? '失败' : '完成') }}</text>
          <text class="notification-remove" @click="remove(item.id)">移除</text>
        </div>
      </div>
    </scroller>
  </div>
</template>
<script>
import { getNotifications, removeNotification, clearCompletedNotifications } from '../../utils/Notifications.js'
export default {
  name: 'notifications',
  data() { return { items: [], timer: null } },
  created() { this.refresh() },
  methods: {
    async refresh() { this.items = await getNotifications() },
    onShow() { this.refresh(); if (!this.timer) this.timer = setInterval(this.refresh, 800) },
    onHide() { if (this.timer) clearInterval(this.timer); this.timer = null },
    onDestroy() { if (this.timer) clearInterval(this.timer); this.timer = null },
    async remove(id) { await removeNotification(id); this.refresh() },
    async clearCompleted() { await clearCompletedNotifications(); this.refresh() },
    stateText(status) { return status === 'active' ? '进行中' : (status === 'failed' ? '失败' : '已完成') },
    goBack() { this.$page.finish() }
  }
}
</script>
<style lang="less">
@import '../../styles/material.less';
.notification-list { flex:1; padding:12px 16px; }
 .notification-card { margin-bottom:10px; padding:14px; border-radius:16px; background-color:@surface-container; }
.notification-heading,.notification-footer { flex-direction:row; align-items:center; }
.notification-title { flex:1; color:@on-surface; font-size:14px; font-weight:bold; }
.notification-state,.notification-percent { color:@on-surface-variant; font-size:11px; }
.notification-message { margin-top:6px; color:@on-surface-variant; font-size:12px; }
.notification-track { height:6px; margin-top:10px; overflow:hidden; border-radius:3px; background-color:@surface-container-highest; }
.notification-fill { height:6px; border-radius:3px; background-color:@primary; }
.notification-footer { margin-top:8px; justify-content:space-between; }
.notification-remove { color:@primary; font-size:11px; }
</style>

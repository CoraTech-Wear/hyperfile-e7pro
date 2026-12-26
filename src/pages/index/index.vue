<template>
  <div class="app-page">
    <div class="welcome-page" v-if="page === 'welcome'" :style="welcomePageStyle">
      <div class="welcome-content">
        <div class="welcome-wordmark" :style="welcomeWordmarkStyle">
          <text class="welcome-word-hyper" :style="welcomeWordStyle">Hyper</text>
          <text class="welcome-word-apps" :style="welcomeWordStyle">Apps</text>
        </div>
        <div class="welcome-next" :style="welcomeNextStyle" @click="finishFirstLaunch">
          <image class="welcome-next-icon" :style="welcomeNextIconStyle" src="/assets/icons/chevron_right.png" />
        </div>
      </div>
    </div>
    <div class="app-topbar" v-else :style="topbarStyle">
      <text class="app-title" v-if="!isPortrait">HyperApps</text>
      <div class="nav-segment" :style="navSegmentStyle">
        <div :class="page === 'local' ? 'nav-item nav-item-active' : 'nav-item'" :style="navItemStyle" @click="switchPage('local')">
          <text :class="page === 'local' ? 'nav-label nav-label-active' : 'nav-label'" :style="navLabelStyle">本地文件</text>
        </div>
        <div :class="(page === 'settings' || page === 'about' || page === 'app-update' || page === 'app-update-settings') ? 'nav-item nav-item-active' : 'nav-item'" :style="navItemStyle" @click="switchPage('settings')">
          <text :class="(page === 'settings' || page === 'about' || page === 'app-update' || page === 'app-update-settings') ? 'nav-label nav-label-active' : 'nav-label'" :style="navLabelStyle">设置</text>
        </div>
        <div :class="(page === 'apps' || page === 'app-manager' || page === 'component-manager' || page === 'component-settings' || page === 'app-store' || page === 'app-store-settings') ? 'nav-item nav-item-active' : 'nav-item'" :style="navItemStyle" @click="switchPage('apps')">
          <text :class="(page === 'apps' || page === 'app-manager' || page === 'component-manager' || page === 'component-settings' || page === 'app-store' || page === 'app-store-settings') ? 'nav-label nav-label-active' : 'nav-label'" :style="navLabelStyle">应用</text>
        </div>
      </div>
      <text class="path-label" v-if="page === 'local'" :style="pathLabelStyle">{{ currentPath }}</text>
      <text class="entry-count" v-if="page === 'local'" :style="entryCountStyle">{{ entries.length }} 项</text>
      <div class="top-spacer"></div>
      <div class="icon-btn" v-if="page === 'local' && currentPath !== '/'" :style="topbarIconStyle" @click="goParent">
        <image class="material-icon" src="/assets/icons/arrow_upward.png" />
      </div>
      <div class="icon-btn gap-left" v-if="page === 'local'" :style="topbarIconStyle" @click="refreshLocal">
        <image class="material-icon" src="/assets/icons/refresh.png" />
      </div>
      <div class="icon-btn gap-left" v-if="page === 'share'" :style="topbarIconStyle" @click="refreshShare">
        <image class="material-icon" src="/assets/icons/refresh.png" />
      </div>
      <div class="icon-btn gap-left" v-if="page === 'app-manager'" :style="topbarIconStyle" @click="switchPage('apps')">
        <image class="material-icon" src="/assets/icons/arrow_back.png" />
      </div>
      <div class="icon-btn gap-left" v-if="page === 'app-manager'" :style="topbarIconStyle" @click="refreshApps">
        <image class="material-icon" src="/assets/icons/refresh.png" />
      </div>
      <div class="icon-btn gap-left" v-if="page === 'app-manager'" :style="topbarIconStyle" @click="openAppInstall">
        <image class="material-icon" src="/assets/icons/add.png" />
      </div>
      <div class="icon-btn gap-left" v-if="page === 'component-manager'" :style="topbarIconStyle" @click="switchPage('apps')">
        <image class="material-icon" src="/assets/icons/arrow_back.png" />
      </div>
      <div class="icon-btn gap-left" v-if="page === 'component-manager'" :style="topbarIconStyle" @click="refreshComponents">
        <image class="material-icon" src="/assets/icons/refresh.png" />
      </div>
      <div class="icon-btn gap-left" v-if="page === 'component-manager'" :style="topbarIconStyle" @click="$falcon.navTo('component-settings')">
        <image class="material-icon" src="/assets/icons/settings.png" />
      </div>
      <div class="icon-btn gap-left" v-if="page === 'app-store'" :style="topbarIconStyle" @click="switchPage('apps')">
        <image class="material-icon" src="/assets/icons/arrow_back.png" />
      </div>
      <div class="icon-btn gap-left" v-if="page === 'app-store'" :style="topbarIconStyle" @click="refreshAppStore">
        <image class="material-icon" src="/assets/icons/refresh.png" />
      </div>
      <div class="icon-btn gap-left" v-if="page === 'app-store'" :style="topbarIconStyle" @click="$falcon.navTo('app-store-settings')">
        <image class="material-icon" src="/assets/icons/settings.png" />
      </div>
      <div class="icon-btn gap-left" v-if="page !== 'welcome'" :style="topbarIconStyle" @click="openNotifications">
        <image class="material-icon" src="/assets/icons/history.png" />
      </div>
    </div>

    <!-- 本地文件：readex-nt 横向卡片书架 -->
    <div class="page-body local-page" v-if="page === 'local'">
      <div v-if="localLoading || localError || entries.length === 0" class="local-status">
        <text v-if="localLoading" class="empty-text">正在读取目录…</text>
        <text v-else-if="localError" class="error-text">{{ localError }}</text>
        <text v-else class="empty-text">此目录为空</text>
      </div>
      <div v-else class="file-list-browser">
        <scroller class="file-list-scroll" scroll-direction="vertical" show-scrollbar="false">
          <div :class="selectedEntry && selectedEntry.path === entry.path ? 'file-list-row file-list-row-selected' : 'file-list-row'" v-for="entry in entries" :key="entry.path" @click="openLocalEntry(entry)">
            <image class="file-list-icon" :src="iconFor(entry)" />
            <div class="file-list-copy">
              <text class="file-list-name">{{ entry.name }}</text>
              <text class="file-list-meta">{{ entry.isDirectory ? '文件夹' : formatSize(entry.size) }}</text>
            </div>
            <image class="file-list-chevron" src="/assets/icons/chevron_right.png" />
          </div>
        </scroller>
        <div v-if="showFileActions && selectedEntry" :class="fileDetailPanelClass">
          <div class="file-detail-heading">
            <text class="file-detail-name">{{ selectedEntry.name }}</text>
            <text class="file-detail-kind">{{ selectedEntry.isDirectory ? '文件夹' : (selectedEntry.extension || '文件') }}</text>
          </div>
          <div class="file-detail-tabs">
            <div :class="fileDetailTab === 'open' ? 'file-detail-tab file-detail-tab-active' : 'file-detail-tab'" @click="fileDetailTab = 'open'">
              <text :class="fileDetailTab === 'open' ? 'file-detail-tab-active-label' : 'file-detail-tab-label'">打开</text>
            </div>
            <div :class="fileDetailTab === 'properties' ? 'file-detail-tab file-detail-tab-active' : 'file-detail-tab'" @click="fileDetailTab = 'properties'">
              <text :class="fileDetailTab === 'properties' ? 'file-detail-tab-active-label' : 'file-detail-tab-label'">属性</text>
            </div>
            <div :class="fileDetailTab === 'operations' ? 'file-detail-tab file-detail-tab-active' : 'file-detail-tab'" @click="fileDetailTab = 'operations'">
              <text :class="fileDetailTab === 'operations' ? 'file-detail-tab-active-label' : 'file-detail-tab-label'">操作</text>
            </div>
          </div>
          <scroller class="file-detail-scroll" scroll-direction="vertical" show-scrollbar="false">
            <div v-if="fileDetailTab === 'open'" class="file-open-list">
              <div v-if="selectedEntry.isDirectory" class="file-open-row" @click="OpenSelectedEntry">
                <image class="file-open-icon" src="/assets/icons/folder_open.png" />
                <text class="file-open-label">打开文件夹</text>
              </div>
              <div v-if="!selectedEntry.isDirectory && textExtensions[selectedEntry.extension]" class="file-open-row" @click="selectOpenWith('read')">
                <image class="file-open-icon" src="/assets/icons/menu_book.png" />
                <text class="file-open-label">文本阅读器</text>
              </div>
              <div v-if="!selectedEntry.isDirectory && imageExtensions[selectedEntry.extension]" class="file-open-row" @click="selectOpenWith('image')">
                <image class="file-open-icon" src="/assets/icons/image.png" />
                <text class="file-open-label">图片查看器</text>
              </div>
              <div v-if="!selectedEntry.isDirectory && videoExtensions[selectedEntry.extension]" class="file-open-row" @click="selectOpenWith('standalone-video')">
                <image class="file-open-icon" src="/assets/icons/apps.png" />
                <text class="file-open-label">独立播放器（测试）</text>
              </div>
              <div v-if="!selectedEntry.isDirectory && selectedEntry.extension === 'AMR'" class="file-open-row" @click="selectOpenWith('amr')">
                <image class="file-open-icon" src="/assets/icons/package.png" />
                <text class="file-open-label">安装 AMR 应用</text>
              </div>
              <div v-if="!selectedEntry.isDirectory && selectedEntry.extension === 'SH'" class="file-open-row" @click="selectOpenWith('shell')">
                <image class="file-open-icon" src="/assets/icons/code.png" />
                <text class="file-open-label">运行脚本</text>
              </div>
              <div v-if="!selectedEntry.isDirectory" class="file-open-row" @click="selectOpenWith('text-preview')">
                <image class="file-open-icon" src="/assets/icons/description.png" />
                <text class="file-open-label">文本查看器</text>
              </div>
            </div>
            <div v-else-if="fileDetailTab === 'properties'" class="file-properties">
              <text class="file-property-label">类型</text>
              <text class="file-property-value">{{ selectedEntry.isDirectory ? '文件夹' : (selectedEntry.extension || '未知格式') }}</text>
              <text class="file-property-label">大小</text>
              <text class="file-property-value">{{ selectedEntry.isDirectory ? '—' : formatSize(selectedEntry.size) }}</text>
              <text class="file-property-label">路径</text>
              <text class="file-property-value">{{ selectedEntry.path }}</text>
            </div>
            <div v-else class="file-operation-list">
              <div class="file-operation-row">
                <div class="file-operation-button" @click="CopyToClipboard">
                  <text class="file-operation-label">复制</text>
                </div>
                <div class="file-operation-button" v-if="clipboardPath" @click="PasteFromClipboard">
                  <text class="file-operation-label">粘贴到此处</text>
                </div>
              </div>
              <div class="file-operation-row">
                <div class="file-operation-button" @click="BeginMove">
                  <text class="file-operation-label">移动</text>
                </div>
                <div class="file-operation-button" @click="OpenRename">
                  <text class="file-operation-label">重命名</text>
                </div>
              </div>
              <div class="file-operation-row">
                <div class="file-operation-button file-operation-button-danger" @click="OpenDelete">
                  <text class="file-operation-danger-label">删除</text>
                </div>
                <div class="file-operation-button" v-if="!selectedEntry.isDirectory && (selectedEntry.extension === 'TXT' || selectedEntry.extension === 'EPUB' || selectedEntry.extension === 'UMD')" @click="AddToShelf">
                  <text class="file-operation-label">加入书架</text>
                </div>
              </div>
              <div class="file-operation-row" v-if="!selectedEntry.isDirectory && imageExtensions[selectedEntry.extension]">
                <div class="file-operation-button" @click="SetAsDesktopWallpaper">
                  <text class="file-operation-label">设为桌面壁纸</text>
                </div>
              </div>
              <text v-if="clipboardName" class="file-detail-hint">剪贴板：{{ clipboardName }}</text>
            </div>
          </scroller>
        </div>
      </div>
    </div>

    <!-- 文件共享：服务与共享目录均为横向卡片 -->
    <div class="page-body share-page" v-else-if="page === 'share'">
      <scroller :class="isPortrait ? 'share-shelf share-shelf-portrait' : 'share-shelf'" :style="{flexDirection: isPortrait ? 'column' : 'row'}" :scroll-direction="isPortrait ? 'vertical' : 'horizontal'" show-scrollbar="false">
        <div :class="isPortrait ? 'share-feature-card share-feature-card-portrait' : 'share-feature-card'">
          <scroller class="card-scroll" scroll-direction="vertical" show-scrollbar="false">
            <text class="section-heading">Wi-Fi 文件共享</text>
            <text class="section-subtitle">{{ running ? '手机或电脑连接同一 Wi-Fi 后扫码访问' : '启动服务后，通过浏览器传输和管理文件' }}</text>
            <div class="share-qr-panel">
              <FlQrcode v-if="running && qrUrl" :text="qrUrl" :size="104" />
              <text class="share-address" v-if="running">{{ qrUrl }}</text>
              
              <text class="share-muted" v-if="!running">服务尚未启动</text>
            </div>
            <div :class="running ? 'primary-action action-stop' : 'primary-action'" @click="Toggle">
              <text :class="running ? 'primary-action-label-stop' : 'primary-action-label'">{{ running ? '停止共享服务' : (initialized ? '启动共享服务' : '初始化并启动') }}</text>
            </div>
            <text class="share-footnote">网页端支持上传、下载、复制、删除和 AMR 安装</text>
          </scroller>
        </div>
        <div :class="isPortrait ? 'share-directory-card share-directory-card-portrait' : 'share-directory-card'">
          <scroller class="card-scroll" scroll-direction="vertical" show-scrollbar="false">
            <text class="section-heading">共享目录</text>
            <text class="share-directory-path">/userdisk/Favorite/HyperFile</text>
            <div class="share-file-summary">
              <text class="share-file-count">{{ files.length }}</text>
              <text class="share-file-count-label">个文件</text>
            </div>
            <div v-if="files.length === 0" class="shared-empty">
              <text class="empty-text">目录暂无文件</text>
            </div>
            <div class="shared-file-row" v-for="f in files" :key="f">
              <image class="shared-file-icon" :src="iconForName(f)" />
              <text class="shared-file-name">{{ f }}</text>
            </div>
            <text class="side-footnote">完整文件操作请在浏览器文件管理器中进行</text>
          </scroller>
        </div>
        <div :class="isPortrait ? 'share-devices-card share-devices-card-portrait' : 'share-devices-card'">
          <scroller class="card-scroll" scroll-direction="vertical" show-scrollbar="false">
            <text class="section-heading">附近的 HyperFile 设备</text>
            <text class="share-muted">同一 Wi-Fi 下自动发现 · {{ devices.length }} 台在线</text>
            <div v-if="devices.length === 0" class="shared-empty">
              <text class="empty-text">{{ running ? '正在搜索设备…' : '启动共享服务后开始搜索' }}</text>
            </div>
            <div class="device-peer-row" v-for="device in devices" :key="device.id">
              <div class="device-peer-info">
                <text class="device-peer-name">{{ device.name || 'HyperFile 设备' }}</text>
                <text class="device-peer-address">{{ device.ip }}:{{ device.port }}</text>
              </div>
              <div class="device-peer-action" @click="OpenPeerPair(device)">
                <text class="device-peer-action-label">配对</text>
              </div>
            </div>
            <text class="side-footnote">选择设备并输入对方“连接信息”里的访问验证码，即可互传文件</text>
          </scroller>
        </div>
        <div :class="isPortrait ? 'share-peer-card share-peer-card-portrait' : 'share-peer-card'" v-if="peerConnected">
          <scroller class="card-scroll" scroll-direction="vertical" show-scrollbar="false">
            <div class="peer-card-head">
              <div class="peer-card-title-wrap">
                <text class="section-heading">{{ peerName }}</text>
                <text class="share-muted">{{ peerBrowseDir ? peerBrowseDir : '共享根目录' }}</text>
              </div>
              <div class="peer-card-actions">
                <div class="peer-mini-button" @click="PeerUpDir"><text class="peer-mini-label">上级</text></div>
                <div class="peer-mini-button" @click="PeerBrowse"><text class="peer-mini-label">刷新</text></div>
                <div class="peer-mini-button peer-mini-button-ghost" @click="DisconnectPeer"><text class="peer-mini-label">断开</text></div>
              </div>
            </div>
            <div v-if="peerListingLoading" class="shared-empty"><text class="empty-text">正在浏览设备文件…</text></div>
            <div v-else-if="peerEntries.length === 0" class="shared-empty"><text class="empty-text">该目录为空</text></div>
            <div class="peer-file-row" v-for="entry in peerEntries" :key="entry.name">
              <div class="peer-file-info" @click="PeerEnterDir(entry)">
                <text class="peer-file-name">{{ entry.directory ? entry.name + '/' : entry.name }}</text>
                <text class="peer-file-meta">{{ entry.directory ? '文件夹' : formatSize(entry.size) }}</text>
              </div>
              <div class="peer-mini-button peer-mini-button-primary" v-if="!entry.directory" @click="PeerFetch(entry)">
                <text class="peer-mini-label peer-mini-label-primary">接收</text>
              </div>
            </div>
            <text class="peer-section-label" v-if="files.length">发送到该设备</text>
            <div class="peer-file-row" v-for="f in files" :key="'push-' + f">
              <div class="peer-file-info"><text class="peer-file-name">{{ f }}</text></div>
              <div class="peer-mini-button peer-mini-button-primary" @click="PeerPush(f)">
                <text class="peer-mini-label peer-mini-label-primary">发送</text>
              </div>
            </div>
            <text class="peer-section-label" v-if="peerVisibleJobs().length">传输进度</text>
            <div class="peer-job-row" v-for="job in peerVisibleJobs()" :key="job.id">
              <div class="peer-job-top">
                <text class="peer-job-label">{{ peerJobLabel(job) }}</text>
                <text class="peer-job-cancel" v-if="job.status === 'running' || job.status === 'queued'" @click="PeerCancelJob(job)">取消</text>
              </div>
              <div class="peer-progress-track"><div class="peer-progress-fill" :style="{ width: peerJobPercent(job) + '%' }"></div></div>
            </div>
          </scroller>
        </div>
        <div :class="isPortrait ? 'share-info-card share-info-card-portrait' : 'share-info-card'">
          <scroller class="card-scroll" scroll-direction="vertical" show-scrollbar="false">
            <text class="section-heading">连接信息</text>
            <text class="share-info-label">访问验证码</text>
            <text class="share-info-value">{{ running ? (updateToken || '读取失败') : '—' }}</text>
            <text class="share-info-label">服务状态</text>
            <text class="share-info-value">{{ running ? '运行中' : '已停止' }}</text>
            <text class="share-info-label">监听端口</text>
            <text class="share-info-value">8080</text>
            <text class="share-info-label">累计接收</text>
            <text class="share-info-value">{{ formatSize(received) }}</text>
          </scroller>
        </div>
      </scroller>
    </div>

    <!-- 设置：每组设置独立成卡片，横向滑动 -->
    <div class="page-body settings-body" v-else-if="page === 'settings'">
      <scroller :class="isPortrait ? 'settings-shelf settings-shelf-portrait' : 'settings-shelf'" :style="{flexDirection: isPortrait ? 'column' : 'row'}" :scroll-direction="isPortrait ? 'vertical' : 'horizontal'" show-scrollbar="false">
        <div :class="isPortrait ? 'settings-card settings-card-wide settings-card-portrait' : 'settings-card settings-card-wide'">
          <scroller class="card-scroll" scroll-direction="vertical" show-scrollbar="false">
            <text class="section-heading">设备与服务</text>
            <div class="setting-line">
              <div class="setting-copy">
                <text class="setting-name">HTTP 文件共享服务</text>
                <text class="setting-description">{{ running ? '独立服务正在运行' : '当前已停止' }}</text>
              </div>
              <text class="setting-value">{{ running ? '运行中' : '已停止' }}</text>
            </div>
            <div class="setting-divider"></div>
            <div class="setting-line">
              <div class="setting-copy">
                <text class="setting-name">服务目录</text>
                <text class="setting-description">独立 HTTP 服务程序与运行日志</text>
              </div>
            </div>
            <text class="setting-path-value">/userdisk/HyperFile</text>
            <div class="setting-divider"></div>
            <div class="setting-line">
              <div class="setting-copy">
                <text class="setting-name">共享目录</text>
                <text class="setting-description">浏览器文件管理器的根目录</text>
              </div>
            </div>
            <text class="setting-path-value">/userdisk/Favorite/HyperFile</text>
          </scroller>
        </div>
        <div :class="isPortrait ? 'settings-card settings-card-actions settings-card-actions-portrait' : 'settings-card settings-card-actions'">
          <scroller class="card-scroll" scroll-direction="vertical" show-scrollbar="false">
            <text class="section-heading">设备维护</text>
            <div class="setting-action-card" @click="EnableADB">
              <text class="setting-name">打开 ADB</text>
              <text class="setting-description">启用设备的 ADB 调试标记</text>
              <text class="setting-chevron">执行</text>
            </div>
            <div class="setting-action-card" @click="RunDiagnostics">
              <text class="setting-name">HTTP 服务诊断</text>
              <text class="setting-description">检查程序文件、启动状态与运行日志</text>
              <text class="setting-chevron">查看</text>
            </div>
          </scroller>
        </div>
        <div :class="isPortrait ? 'settings-card settings-card-about settings-card-about-portrait' : 'settings-card settings-card-about'">
          <div class="about-entry" @click="switchPage('about')">
            <image class="about-entry-icon" src="/assets/icons/info.png" />
            <div class="about-entry-text">
              <text class="about-entry-title">关于 HyperApps</text>
              <text class="about-entry-version">版本 {{ appVersion }}</text>
            </div>
            <text class="setting-chevron">查看</text>
          </div>
        </div>
      </scroller>
    </div>

    <div class="page-body apps-body" v-else-if="page === 'apps'">
      <scroller :class="isPortrait ? 'apps-shelf apps-shelf-portrait' : 'apps-shelf'" :style="appsShelfStyle" :scroll-direction="isPortrait ? 'vertical' : 'horizontal'" show-scrollbar="false">
        <div :class="isPortrait ? 'app-card app-card-portrait' : 'app-card'" :style="appCardStyle" v-for="app in appEntries" :key="app.action" @click="openApp(app)">
          <div class="app-card-icon-box">
            <image class="app-card-icon" :src="app.icon" />
          </div>
          <text class="app-card-name">{{ app.name }}</text>
        </div>
      </scroller>
    </div>

    <div class="page-body apps-body app-manager-body" v-else-if="page === 'app-manager'">
      <div v-if="appsLoading" class="local-status">
        <text class="empty-text">正在读取已安装应用…</text>
      </div>
      <div v-else-if="appsError" class="local-status">
        <text class="error-text">{{ appsError }}</text>
      </div>
      <div v-else-if="installedApps.length === 0" class="local-status">
        <text class="empty-text">没有已安装的应用</text>
      </div>
      <div v-else :class="localBrowserClass">
        <scroller :class="localShelfClass" :style="localShelfStyle" :scroll-direction="isPortrait ? 'vertical' : 'horizontal'" show-scrollbar="false">
          <div :class="managedAppCardClass(app)" :style="localFileCardStyle" v-for="app in appManagerEntries" :key="managedEntryKey(app)" @click="selectManagedEntry(app)">
            <div :class="isPortrait ? 'local-card-cover local-card-cover-portrait' : 'local-card-cover'" :style="localCardCoverStyle">
              <image class="local-card-icon" :src="managedEntryIcon(app)" />
            </div>
            <div :class="isPortrait ? 'local-card-name-viewport local-card-name-viewport-portrait' : 'local-card-name-viewport'">
              <text class="local-card-name">{{ app.name || app.appid }}</text>
            </div>
            <text class="local-card-meta">{{ managedEntryMeta(app) }}</text>
          </div>
        </scroller>
        <div v-if="selectedManagedApp" :class="fileDetailPanelClass">
          <div class="file-detail-heading">
            <text class="file-detail-name">{{ selectedManagedApp.name || selectedManagedApp.appid }}</text>
            <text class="file-detail-kind">已安装应用</text>
          </div>
          <div class="file-detail-tabs">
            <div :class="appManagerDetailTab === 'start' ? 'file-detail-tab file-detail-tab-active' : 'file-detail-tab'" @click="appManagerDetailTab = 'start'">
              <text :class="appManagerDetailTab === 'start' ? 'file-detail-tab-active-label' : 'file-detail-tab-label'">启动</text>
            </div>
            <div :class="appManagerDetailTab === 'properties' ? 'file-detail-tab file-detail-tab-active' : 'file-detail-tab'" @click="appManagerDetailTab = 'properties'">
              <text :class="appManagerDetailTab === 'properties' ? 'file-detail-tab-active-label' : 'file-detail-tab-label'">属性</text>
            </div>
            <div :class="appManagerDetailTab === 'operations' ? 'file-detail-tab file-detail-tab-active' : 'file-detail-tab'" @click="appManagerDetailTab = 'operations'">
              <text :class="appManagerDetailTab === 'operations' ? 'file-detail-tab-active-label' : 'file-detail-tab-label'">操作</text>
            </div>
          </div>
          <scroller class="file-detail-scroll" scroll-direction="vertical" show-scrollbar="false">
            <div v-if="appManagerDetailTab === 'start'" class="file-open-list">
              <div class="file-open-row" @click="StartManagedApp(selectedManagedApp)">
                <image class="file-open-icon" :src="managedEntryIcon(selectedManagedApp)" />
                <text class="file-open-label">启动应用</text>
              </div>
            </div>
            <div v-else-if="appManagerDetailTab === 'properties'" class="file-properties">
              <text class="file-property-label">名称</text>
              <text class="file-property-value">{{ selectedManagedApp.name || selectedManagedApp.appid }}</text>
              <text class="file-property-label">App ID</text>
              <text class="file-property-value">{{ selectedManagedApp.appid }}</text>
              <text class="file-property-label">版本</text>
              <text class="file-property-value">{{ selectedManagedApp.version || '未知' }}</text>
            </div>
            <div v-else class="file-operation-list">
              <div class="file-operation-row">
                <div class="file-operation-button" @click="openManagedAppDirectory(selectedManagedApp)">
                  <text class="file-operation-label">打开应用目录</text>
                </div>
                <div class="file-operation-button file-operation-button-danger" @click="ConfirmUninstallApp(selectedManagedApp)">
                  <text class="file-operation-danger-label">卸载应用</text>
                </div>
              </div>
            </div>
          </scroller>
        </div>
      </div>
    </div>

    <div class="page-body apps-body app-manager-body component-manager-body" v-else-if="page === 'component-manager'">
      <div v-if="componentLoading" class="local-status"><text class="empty-text">正在获取组件列表…</text></div>
      <div v-else-if="componentError" class="local-status"><text class="error-text">{{ componentError }}</text></div>
      <div v-else-if="componentReleases.length === 0" class="local-status"><text class="empty-text">暂无可用组件版本</text></div>
      <div v-else :class="localBrowserClass">
        <scroller :class="localShelfClass" :style="localShelfStyle" :scroll-direction="isPortrait ? 'vertical' : 'horizontal'" show-scrollbar="false">
          <div :class="componentSelected && componentSelected.id === release.id ? (isPortrait ? 'local-file-card local-file-card-portrait local-file-card-selected' : 'local-file-card local-file-card-selected') : (isPortrait ? 'local-file-card local-file-card-portrait' : 'local-file-card')" :style="localFileCardStyle" v-for="release in componentReleases" :key="release.id" @click="selectComponentRelease(release)">
            <div :class="isPortrait ? 'local-card-cover local-card-cover-portrait' : 'local-card-cover'" :style="localCardCoverStyle"><image class="local-card-icon" src="/assets/icons/package.png" /></div>
            <div :class="isPortrait ? 'local-card-name-viewport local-card-name-viewport-portrait' : 'local-card-name-viewport'"><text class="local-card-name">Video Player</text></div>
            <text class="local-card-meta">{{ release.tag_name }}</text>
          </div>
        </scroller>
        <div v-if="componentSelected" :class="fileDetailPanelClass">
          <div class="file-detail-heading">
            <text class="file-detail-name">Video Player</text>
            <text class="file-detail-kind">{{ componentInstalled ? '已安装组件' : '可安装组件' }}</text>
          </div>
          <div class="file-detail-tabs">
            <div :class="componentDetailTab === 'install' ? 'file-detail-tab file-detail-tab-active' : 'file-detail-tab'" @click="componentDetailTab = 'install'"><text :class="componentDetailTab === 'install' ? 'file-detail-tab-active-label' : 'file-detail-tab-label'">安装</text></div>
            <div :class="componentDetailTab === 'properties' ? 'file-detail-tab file-detail-tab-active' : 'file-detail-tab'" @click="componentDetailTab = 'properties'"><text :class="componentDetailTab === 'properties' ? 'file-detail-tab-active-label' : 'file-detail-tab-label'">属性</text></div>
          </div>
          <scroller class="file-detail-scroll" scroll-direction="vertical" show-scrollbar="false">
            <div v-if="componentDetailTab === 'install'" class="file-open-list">
              <div class="file-open-row" @click="installSelectedComponent"><image class="file-open-icon" src="/assets/icons/package.png" /><text class="file-open-label">{{ componentInstalling ? '正在安装…' : (componentInstalled ? '重新安装 / 更新' : '下载并安装') }}</text></div>
              <div v-if="componentInstalled" class="file-open-row" @click="uninstallSelectedComponent"><image class="file-open-icon" src="/assets/icons/remove.png" /><text class="file-open-label">卸载组件</text></div>
              <text class="file-detail-hint">版本：{{ componentSelected.tag_name }}</text>
              <text class="file-detail-hint">{{ componentUpdateState === 'available' ? '发现新提交，可更新' : (componentUpdateState === 'current' ? '当前提交已是最新' : (componentUpdateState === 'unknown' && componentInstalled ? '当前安装版本缺少提交记录' : '')) }}</text>
              <text class="file-detail-hint">安装前会校验组件 ID、设备架构和 SHA256。</text>
              <text v-if="componentStatus" class="file-detail-hint">{{ componentStatus }}</text>
            </div>
            <div v-else-if="componentDetailTab === 'properties'" class="file-properties">
              <text class="file-property-label">组件 ID</text><text class="file-property-value">hyperfile.video-player</text>
              <text class="file-property-label">App ID</text><text class="file-property-value">8026111800000010</text>
              <text class="file-property-label">设备架构</text><text class="file-property-value">Youdao X5 · ARMv7HF</text>
              <text class="file-property-label">版本</text><text class="file-property-value">{{ componentSelected.tag_name }}</text>
            </div>
          </scroller>
        </div>
      </div>
    </div>

    <div class="page-body apps-body app-manager-body app-store-body" v-else-if="page === 'app-store'">
      <div v-if="appStoreLoading" class="local-status"><text class="empty-text">正在读取 Apps Gallery…</text></div>
      <div v-else-if="appStoreError" class="local-status"><text class="error-text">{{ appStoreError }}</text></div>
      <div v-else-if="appStoreEntries.length === 0" class="local-status"><text class="empty-text">{{ appStoreStatus || '当前频道暂无可用应用' }}</text></div>
      <div v-else :class="localBrowserClass">
        <scroller :class="localShelfClass" :style="localShelfStyle" :scroll-direction="isPortrait ? 'vertical' : 'horizontal'" show-scrollbar="false">
          <div :class="appStoreSelected && appStoreSelected.key === app.key ? (isPortrait ? 'local-file-card local-file-card-portrait local-file-card-selected' : 'local-file-card local-file-card-selected') : (isPortrait ? 'local-file-card local-file-card-portrait' : 'local-file-card')" :style="localFileCardStyle" v-for="app in appStoreEntries" :key="app.key" @click="selectStoreApp(app)">
            <div class="local-card-cover"><image class="local-card-icon" src="/assets/icons/package.png" /></div>
            <div :class="isPortrait ? 'local-card-name-viewport local-card-name-viewport-portrait' : 'local-card-name-viewport'"><text class="local-card-name">{{ app.name }}</text></div>
            <text class="local-card-meta">{{ app.version }} · {{ app.sourceType === 'release' ? 'Nightly' : 'Release' }}</text>
          </div>
        </scroller>
        <div v-if="appStoreSelected" :class="fileDetailPanelClass">
          <div class="file-detail-heading">
            <text class="file-detail-name">{{ appStoreSelected.name }}</text>
            <text class="file-detail-kind">{{ appStoreSelected.installed ? '已安装' : (appStoreSelected.sourceType === 'component' ? 'Nightly 组件' : (appStoreSelected.sourceType === 'release' ? 'Nightly' : 'Release')) }}</text>
          </div>
          <div class="file-detail-tabs">
            <div :class="appStoreDetailTab === 'install' ? 'file-detail-tab file-detail-tab-active' : 'file-detail-tab'" @click="appStoreDetailTab = 'install'"><text :class="appStoreDetailTab === 'install' ? 'file-detail-tab-active-label' : 'file-detail-tab-label'">安装</text></div>
            <div :class="appStoreDetailTab === 'properties' ? 'file-detail-tab file-detail-tab-active' : 'file-detail-tab'" @click="appStoreDetailTab = 'properties'"><text :class="appStoreDetailTab === 'properties' ? 'file-detail-tab-active-label' : 'file-detail-tab-label'">属性</text></div>
          </div>
          <scroller class="file-detail-scroll" scroll-direction="vertical" show-scrollbar="false">
            <div v-if="appStoreDetailTab === 'install'" class="file-open-list">
              <div class="file-open-row" @click="installStoreApp"><image class="file-open-icon" src="/assets/icons/package.png" /><text class="file-open-label">{{ appStoreInstalling ? '正在下载并安装…' : (appStoreSelected.installed ? '重新安装 / 更新' : '下载并安装') }}</text></div>
              <div v-if="appStoreSelected.installed" class="file-open-row" @click="uninstallStoreApp"><image class="file-open-icon" src="/assets/icons/remove.png" /><text class="file-open-label">卸载</text></div>
              <text class="file-detail-hint">版本：{{ appStoreSelected.version }}</text>
              <text class="file-detail-hint">{{ appStoreSelected.description || '暂无应用简介' }}</text>
              <text class="file-detail-hint">来源：{{ appStoreSelected.repository }}</text>
              <text class="file-detail-hint">{{ appStoreSelected.updateState === 'available' ? '发现新提交，可更新' : (appStoreSelected.updateState === 'current' ? '当前提交已是最新' : (appStoreSelected.updateState === 'unknown' && appStoreSelected.installed ? '当前安装版本缺少提交记录' : '')) }}</text>
              <text v-if="appStoreStatus" class="file-detail-hint">{{ appStoreStatus }}</text>
            </div>
            <div v-else class="file-properties">
              <text class="file-property-label">App ID</text><text class="file-property-value">{{ appStoreSelected.appid }}</text>
              <text class="file-property-label">版本</text><text class="file-property-value">{{ appStoreSelected.version }}</text>
              <text class="file-property-label">平台</text><text class="file-property-value">Youdao X5 · ARMv7HF</text>
              <text class="file-property-label">发布频道</text><text class="file-property-value">{{ appStoreSelected.channel || '通用' }}</text>
              <text class="file-property-label">来源类型</text><text class="file-property-value">{{ appStoreSelected.sourceType === 'component' ? 'HyperApps Component' : (appStoreSelected.sourceType === 'release' ? 'GitHub Dev Release' : 'Release 应用索引') }}</text>
            </div>
          </scroller>
        </div>
      </div>
    </div>





    <div :class="aboutBodyClass" v-else-if="page === 'about'">
      <div :class="aboutLeftClass">
        <div class="about-wordmark" :style="{flexDirection: 'row'}">
          <text class="about-word-hyper">Hyper</text>
          <text class="about-word-file">Apps</text>
        </div>
        <text class="about-version">版本 {{ appVersion }}</text>
        <text class="about-update-status" @click="$falcon.navTo('app-update')">{{ updateStatus === 'checking' ? '正在检测更新…' : (updateStatus === 'available' ? '发现新版本，点击查看详情' : (updateStatus === 'current' ? '已是最新版本，查看更新信息' : (updateStatus === 'error' ? '检测更新失败，点击重试' : '点击检查更新'))) }}</text>
      </div>
      <div :class="aboutRightPanelClass">
        <scroller class="about-info-scroll" scroll-direction="vertical" show-scrollbar="false">
          <div class="about-info-content">
            <div class="about-info-row" :style="{flexDirection: 'row'}">
              <text class="about-info-label">提交</text>
              <text class="about-info-value">{{ buildCommit }}</text>
            </div>
            <div class="about-info-row" :style="{flexDirection: 'row'}">
              <text class="about-info-label">分支</text>
              <text class="about-info-value">{{ buildBranch }}</text>
            </div>
            <div class="about-info-row" :style="{flexDirection: 'row'}">
              <text class="about-info-label">构建时间</text>
              <text class="about-info-value">{{ buildDate }}</text>
            </div>
            <div class="about-info-row" :style="{flexDirection: 'row'}">
              <text class="about-info-label">仓库</text>
              <text class="about-info-value">{{ repoUrl }}</text>
            </div>
            <div class="about-info-row" :style="{flexDirection: 'row'}">
              <text class="about-info-label">许可</text>
              <text class="about-info-value">{{ license }}</text>
            </div>
          </div>
        </scroller>
      </div>
    </div>





    <div class="toast" v-if="toast">
      <text class="toast-text">{{ toast }}</text>
    </div>

    <div class="dialog-mask pagination-loading-mask" v-if="paginationLoading">
      <div class="dialog-card pagination-loading-card">
        <text class="dialog-title">正在生成分页缓存</text>
        <text class="dialog-description">正在识别章节并保存分页，请稍候…</text>
      </div>
    </div>

    <div class="dialog-mask" v-if="showMovePicker">
      <div class="dialog-card move-picker-card" :style="movePickerStyle">
        <text class="dialog-title">移动到文件夹</text>
        <text class="dialog-description">{{ moveTargetPath }}</text>
        <div class="move-picker-toolbar">
          <div class="dialog-button" @click="moveTargetUp">
            <text class="dialog-button-label">上级</text>
          </div>
          <div class="dialog-button dialog-button-primary" @click="ConfirmMove">
            <text class="dialog-button-primary-label">移动到此处</text>
          </div>
          <div class="dialog-button" @click="cancelMove">
            <text class="dialog-button-label">取消</text>
          </div>
        </div>
        <text v-if="moveError" class="error-text">{{ moveError }}</text>
        <scroller class="move-picker-scroll" scroll-direction="vertical" show-scrollbar="false">
          <text v-if="moveLoading" class="empty-text">正在读取文件夹…</text>
          <div class="move-folder-row" v-for="folder in moveDirectories" :key="folder.path" @click="openMoveFolder(folder)">
            <image class="move-folder-icon" src="/assets/icons/folder.png" width="26" height="26" />
            <text class="move-folder-name">{{ folder.name }}</text>
            <text class="move-folder-chevron">打开 ›</text>
          </div>
          <text v-if="!moveLoading && !moveError && moveDirectories.length === 0" class="empty-text">此处没有子文件夹</text>
        </scroller>
      </div>
    </div>

    <div class="dialog-mask" v-if="showPeerPair">
      <div class="dialog-card" :style="dialogCardStyle">
        <text class="dialog-title">配对该设备</text>
        <text class="dialog-description">设备：{{ peerPairName }}（{{ peerPairIp }}:{{ peerPairPort }}）</text>
        <text class="dialog-description">请输入对方设备“连接信息”里显示的访问验证码。</text>
        <div class="text-input" @click="OpenPeerCodeEditor"><text :class="peerCodeInput ? 'text-input-value' : 'text-input-placeholder'">{{ peerCodeInput || '点击输入访问验证码' }}</text></div>
        <div class="dialog-actions">
          <div class="dialog-button" @click="CancelPeerPair">
            <text class="dialog-button-label">取消</text>
          </div>
          <div class="dialog-button dialog-button-primary" @click="ConfirmPeerPair">
            <text class="dialog-button-primary-label">连接</text>
          </div>
        </div>
      </div>
    </div>

    <div class="dialog-mask" v-if="showRename">
      <div class="dialog-card" :style="dialogCardStyle">
        <text class="dialog-title">重命名</text>
        <div class="text-input" @click="OpenRenameEditor"><text :class="renameValue ? 'text-input-value' : 'text-input-placeholder'">{{ renameValue || '点击输入新文件名' }}</text></div>
        <div class="dialog-actions">
          <div class="dialog-button" @click="CancelRename">
            <text class="dialog-button-label">取消</text>
          </div>
          <div class="dialog-button dialog-button-primary" @click="ConfirmRename">
            <text class="dialog-button-primary-label">保存</text>
          </div>
        </div>
      </div>
    </div>

    <div class="dialog-mask" v-if="showDelete">
      <div class="dialog-card" :style="dialogCardStyle">
        <text class="dialog-title">删除文件</text>
        <text class="dialog-description">确认删除《{{ selectedEntry ? selectedEntry.name : '' }}》？删除后无法恢复。</text>
        <div class="dialog-actions">
          <div class="dialog-button" @click="showDelete = false">
            <text class="dialog-button-label">取消</text>
          </div>
          <div class="dialog-button dialog-button-primary" @click="ConfirmDelete">
            <text class="dialog-button-primary-label">删除</text>
          </div>
        </div>
      </div>
    </div>

    <div class="dialog-mask" v-if="showInstallConfirm">
      <div class="dialog-card" :style="dialogCardStyle">
        <text class="dialog-title">{{ isPendingSelfUpdate ? '更新 HyperFile' : '安装应用' }}</text>
        <text v-if="isPendingSelfUpdate" class="dialog-description">
          已识别为当前 HyperFile。确认后将由独立更新器替换应用，完成后自动重新启动。
        </text>
        <text v-if="installInfoLoading" class="dialog-description">正在读取 AMR 应用信息…</text>
        <text v-else-if="pendingInstallInfo" class="dialog-description">应用名称：{{ pendingInstallInfo.appName || '未提供' }}</text>
        <text v-if="pendingInstallInfo" class="dialog-description">App ID：{{ pendingInstallInfo.appid || '未提供' }}</text>
        <text v-if="pendingInstallInfo" class="dialog-description">版本：{{ pendingInstallInfo.version || '未提供' }}</text>
        <text v-if="pendingInstallInfo && pendingInstallInfo.description" class="dialog-description">简介：{{ pendingInstallInfo.description }}</text>
        <text v-if="!installInfoLoading && !pendingInstallInfo" class="dialog-description">
          {{ pendingInstallInfoError || '未读取到应用信息' }}
        </text>
        <text class="dialog-path">{{ pendingInstallPath }}</text>
        <div class="dialog-actions">
          <div class="dialog-button" @click="showInstallConfirm = false">
            <text class="dialog-button-label">取消</text>
          </div>
          <div class="dialog-button dialog-button-primary" @click="InstallLocalAmr">
            <text class="dialog-button-label dialog-button-primary-label">{{ installInfoLoading ? '读取中…' : (isPendingSelfUpdate ? '更新' : '安装') }}</text>
          </div>
        </div>
      </div>
    </div>

    <div class="dialog-mask" v-if="showAppUninstallConfirm">
      <div class="dialog-card" :style="dialogCardStyle">
        <text class="dialog-title">卸载应用</text>
        <text class="dialog-description">确认卸载 {{ selectedApp ? (selectedApp.name || selectedApp.appid) : '' }}？此操作无法撤销。</text>
        <text class="dialog-description" v-if="selectedApp">App ID：{{ selectedApp.appid }}</text>
        <div class="dialog-actions">
          <div class="dialog-button" @click="showAppUninstallConfirm = false">
            <text class="dialog-button-label">取消</text>
          </div>
          <div class="dialog-button dialog-button-primary" @click="UninstallManagedApp">
            <text class="dialog-button-label dialog-button-primary-label">卸载</text>
          </div>
        </div>
      </div>
    </div>

    <div class="dialog-mask" v-if="showScriptConfirm">
      <div class="dialog-card" :style="dialogCardStyle">
        <text class="dialog-title">运行 Shell 脚本</text>
        <text class="dialog-description">安全提示：脚本会以当前应用权限执行系统命令，可能修改或删除文件、改变系统设置。只运行你自己编写或确认可信的脚本。</text>
        <text class="dialog-path">{{ pendingScriptPath }}</text>
        <text class="dialog-description">若文件没有执行权限，HyperFile 会先尝试添加执行权限（chmod +x），然后运行。</text>
        <div class="dialog-actions">
          <div class="dialog-button" @click="showScriptConfirm = false">
            <text class="dialog-button-label">取消</text>
          </div>
          <div class="dialog-button dialog-button-primary" @click="RunShellScript">
            <text class="dialog-button-label dialog-button-primary-label">确认运行</text>
          </div>
        </div>
      </div>
    </div>

    <div class="dialog-mask" v-if="showScriptResult">
      <div class="dialog-card diagnostics-card">
        <text class="dialog-title">{{ scriptRunning ? '脚本运行中' : '脚本运行结果' }}</text>
        <text class="diagnostic-label">{{ scriptResultTitle }}</text>
        <scroller class="diagnostics-scroll" scroll-direction="vertical" show-scrollbar="false">
          <text class="script-output">{{ scriptResultText }}</text>
        </scroller>
        <div class="dialog-actions">
          <div class="dialog-button dialog-button-primary" @click="showScriptResult = false">
            <text class="dialog-button-label dialog-button-primary-label">关闭</text>
          </div>
        </div>
      </div>
    </div>

    <div class="dialog-mask" v-if="showSetupConfirm">
      <div class="dialog-card" :style="dialogCardStyle">
        <text class="dialog-title">首次配置共享服务</text>
        <text class="dialog-description">需要先将独立 HTTP 服务程序复制到设备并设置执行权限。此步骤不会立即启动服务。</text>
        <text class="dialog-path">/userdisk/HyperFile/hyperfile-httpd</text>
        <div class="dialog-actions">
          <div class="dialog-button" @click="showSetupConfirm = false">
            <text class="dialog-button-label">暂不配置</text>
          </div>
          <div class="dialog-button dialog-button-primary" @click="ConfirmSetup">
            <text class="dialog-button-label dialog-button-primary-label">开始初始化</text>
          </div>
        </div>
      </div>
    </div>

    <div class="dialog-mask" v-if="showDiagnostics">
      <div class="dialog-card diagnostics-card">
        <text class="dialog-title">HTTP 服务诊断</text>
        <scroller class="diagnostics-scroll" scroll-direction="vertical" show-scrollbar="false">
          <div class="diagnostic-row" v-for="line in diagnosticLines" :key="line.label">
            <text class="diagnostic-label">{{ line.label }}</text>
            <text class="diagnostic-value">{{ line.value }}</text>
          </div>
        </scroller>
        <div class="dialog-actions">
          <div class="dialog-button dialog-button-primary" @click="showDiagnostics = false">
            <text class="dialog-button-label dialog-button-primary-label">关闭</text>
          </div>
        </div>
      </div>
    </div>
  </div>
</template>

<script>
import FlQrcode from 'falcon-ui/src/packages/qr-code/index.vue'
import { fs, copyPath } from '../../utils/FileSystem/FileSystem.js'
import { withTimeout } from '../../utils/async.js'
import { setReaderTarget, getReaderSettings, loadReaderSettings } from '../../utils/ReaderSession.js'
import { addBook } from '../../utils/Bookshelf.js'
import BuildInfo from '../../utils/BuildInfo.js'
import { addNotification, updateNotification, completeNotification } from '../../utils/Notifications.js'
import { beginTextEdit } from '../../utils/FalconTextInput.js'
const HYPERFILE_APP_ID = '8026111800000002'
const MINIAPP_PACKAGE_DIR = '/userdisk/secondary/miniapp/data/mini_app/pkg'
const UPLOAD_DIR = '/userdisk/Favorite/HyperFile'
const HTTP_ROOT = '/userdisk'
const DATA_DIR = '/userdisk/HyperFile_Data'
const LAST_PATH_FILE = DATA_DIR + '/last-directory.json'
const PORT = 8080

async function getHttp() {
  return import('hyperfile_http').then((m) => m.default || m)
}

function isDirectory(item) {
  if (typeof item.isDirectory === 'function') return item.isDirectory()
  if (typeof item.isDirectory === 'boolean') return item.isDirectory
  return false
}

function normalizePath(path) {
  const value = String(path || '/').replace(/\\/g, '/')
  const parts = value.split('/')
  const normalized = []
  for (let i = 0; i < parts.length; i++) {
    if (!parts[i] || parts[i] === '.') continue
    if (parts[i] === '..') normalized.pop()
    else normalized.push(parts[i])
  }
  return '/' + normalized.join('/')
}

function joinPath(parent, name) {
  return (parent === '/' ? '' : parent) + '/' + name
}

// 扩展名 → assets/icons 图标名（readex-nt 做法：随 AMR 打包的 Material PNG）
const EXT_ICONS = {
  PDF: 'pdf',
  TXT: 'text', MD: 'text', LOG: 'text', NOTE: 'text', SRT: 'text', INI: 'text', CFG: 'text', CONF: 'text',
  DOC: 'doc', DOCX: 'doc', RTF: 'doc', ODT: 'doc', WPS: 'doc',
  XLS: 'sheet', XLSX: 'sheet', CSV: 'sheet', ODS: 'sheet',
  PPT: 'slides', PPTX: 'slides', ODP: 'slides',
  JPG: 'image', JPEG: 'image', PNG: 'image', GIF: 'image', WEBP: 'image', BMP: 'image', SVG: 'image', ICO: 'image',
  MP3: 'audio', WAV: 'audio', FLAC: 'audio', AAC: 'audio', M4A: 'audio', OGG: 'audio', WMA: 'audio', MID: 'audio',
  MP4: 'video', MKV: 'video', AVI: 'video', MOV: 'video', FLV: 'video', WMV: 'video', WEBM: 'video', '3GP': 'video', RMVB: 'video',
  ZIP: 'archive', RAR: 'archive', '7Z': 'archive', TAR: 'archive', GZ: 'archive', TGZ: 'archive', BZ2: 'archive', XZ: 'archive',
  APK: 'apk',
  AMR: 'package',
  SH: 'code', JS: 'code', PY: 'code', C: 'code', CPP: 'code', H: 'code', JAVA: 'code', TS: 'code',
  JSON: 'code', XML: 'code', YML: 'code', YAML: 'code', CSS: 'code', LUA: 'code', SQL: 'code',
  HTML: 'web', HTM: 'web', URL: 'web'
}

function iconPathForName(name, directory) {
  if (directory) return '/assets/icons/folder.png'
  const value = String(name || '')
  const dot = value.lastIndexOf('.')
  const ext = dot > 0 ? value.slice(dot + 1).toUpperCase() : ''
  return '/assets/icons/' + (EXT_ICONS[ext] || 'file') + '.png'
}

// 可用内置阅读器打开的文本类扩展名
const TEXT_EXTS = {
  TXT: 1, EPUB: 1, UMD: 1, MD: 1, LOG: 1, NOTE: 1, SRT: 1, INI: 1, CFG: 1, CONF: 1,
  JSON: 1, XML: 1, YML: 1, YAML: 1, CSV: 1,
  SH: 1, JS: 1, PY: 1, C: 1, CPP: 1, H: 1, JAVA: 1, TS: 1, CSS: 1, LUA: 1, SQL: 1,
  HTML: 1, HTM: 1
}

const IMAGE_EXTS = {
  JPG: 1, JPEG: 1, PNG: 1, GIF: 1, WEBP: 1, BMP: 1
}

const VIDEO_EXTS = {
  MP4: 1, MKV: 1, AVI: 1, MOV: 1, FLV: 1, WMV: 1, WEBM: 1,
  '3GP': 1, RMVB: 1, M4V: 1, MPEG: 1, MPG: 1, TS: 1
}

export default {
  name: 'index',
  components: { FlQrcode },
  data() {
    return {
      page: 'welcome',
      firstLaunchResolved: false,
      currentPath: '/userdisk/Favorite/HyperFile',
      lastPathRestored: false,
      initialLoadPromise: null,
      entries: [],
      localLoading: false,
      localError: '',
      running: false,
      initialized: false,
      ip: '',
      qrUrl: '',
      updateToken: '',
      received: 0,
      files: [],
      devices: [],
      deviceRefreshScheduled: false,
      peerConnected: false,
      peerName: '',
      peerIp: '',
      peerPort: 8080,
      peerCode: '',
      peerBrowseDir: '',
      peerEntries: [],
      peerListingLoading: false,
      peerJobs: [],
      peerRefreshScheduled: false,
      showPeerPair: false,
      peerPairName: '',
      peerPairIp: '',
      peerPairPort: 8080,
      peerCodeInput: '',
      activeTextInput: null,
      appEntries: [
        { name: '桌面', icon: '/assets/icons/apps.png', action: 'desktop' },
        { name: 'Wi-Fi 共享', icon: '/assets/icons/wifi.png', action: 'share' },
        { name: 'Readex 书架', icon: '/assets/icons/menu_book.png', action: 'shelf' },
        { name: '独立阅读器', icon: '/assets/icons/menu_book.png', action: 'standalone-reader' },
        { name: '应用管理', icon: '/assets/icons/package.png', action: 'app-manager' },
        { name: 'Apps Gallery', icon: '/assets/icons/package.png', action: 'app-store' }
      ],
      installedApps: [],
      selectedManagedApp: null,
      appManagerDetailTab: 'start',
      appsLoading: false,
      appsError: '',
      toast: '',
      appVersion: BuildInfo.version || '0.2.0',
      buildBranch: BuildInfo.branch || 'local',
      buildCommit: BuildInfo.commit || 'local',
      buildDate: BuildInfo.builtAt || '—',
      repoUrl: 'github.com/CoraTech-Wear/hyperfile-e7pro',
      license: 'GPL-3.0',
      paginationLoading: false,
      showSetupConfirm: false,
      showDiagnostics: false,
      diagnosticLines: [],
      showFileActions: false,
      selectedEntry: null,
      fileDetailTab: 'open',
      textExtensions: TEXT_EXTS,
      imageExtensions: IMAGE_EXTS,
      videoExtensions: VIDEO_EXTS,
      clipboardPath: '',
      clipboardName: '',
      clipboardIsDirectory: false,
      showMovePicker: false,
      movingEntry: null,
      moveTargetPath: '',
      moveDirectories: [],
      moveLoading: false,
      moveLoadGeneration: 0,
      moveError: '',
      showRename: false,
      renameValue: '',
      showDelete: false,
      showInstallConfirm: false,
      pendingInstallPath: '',
      pendingInstallInfo: null,
      pendingInstallInfoError: '',
      installInfoLoading: false,
      showAppUninstallConfirm: false,
      selectedApp: null,
      showScriptConfirm: false,
      pendingScriptPath: '',
      showScriptResult: false,
      scriptResultTitle: '',
      scriptResultText: '',
      scriptRunning: false,
      componentReleases: [],
      componentSelected: null,
      componentLoading: false,
      componentError: '',
      componentStatus: '',
      componentProxyPrefix: '',
      componentInstalling: false,
      componentInstalled: false,
      componentInstalledCommit: '',
      componentUpdateState: 'unknown',
      componentDetailTab: 'install',
      appStoreEntries: [],
      appStoreSelected: null,
      appStoreLoading: false,
      appStoreError: '',
      appStoreStatus: '',
      appStoreChannel: 'stable',
      appStoreDetailTab: 'install',
      appStoreInstalling: false,
      appStoreProxyPrefix: '',
      appStoreRepositories: [],
      appStoreInstalledSources: {},
      updateStatus: 'idle',
      appUpdateManifest: null,
      appUpdateStatus: '',
      appUpdateChecking: false,
      appUpdateInstalling: false,
      updateChannel: 'stable'
    }
  },
  // 首次加载由 Vue created 触发（必火）；页面钩子双保险：
  // methods 同名项供 BasePage._callRootHook 转发，顶层同名项供运行时 $options 直调。
  created() {
    console.log('[HyperFile][index] created: start initial load')
    this.initializePage()
  },
  onShow() { if (this && this.initializePage) this.initializePage() },
  onHide() { if (this && this.lastPathRestored) this.saveLastPath() },
  computed: {
    isPortrait() {
      const layout = globalThis.$deviceProfile && globalThis.$deviceProfile.layout
      return Boolean(layout) && layout.logicalHeight > layout.logicalWidth
    },
    welcomePageStyle() {
      return this.isPortrait ? { padding: '0 24px' } : {}
    },
    welcomeWordmarkStyle() {
      return this.isPortrait ? { width: '0px', flex: 1 } : {}
    },
    welcomeWordStyle() {
      return this.isPortrait ? { fontSize: '36px' } : {}
    },
    welcomeNextStyle() {
      return this.isPortrait
        ? { width: '72px', height: '72px', borderRadius: '24px', marginLeft: '6px' }
        : {}
    },
    welcomeNextIconStyle() {
      return this.isPortrait ? { width: '36px', height: '36px' } : {}
    },
    localBrowserClass() {
      return this.isPortrait ? 'local-browser local-browser-portrait' : 'local-browser'
    },
    localShelfClass() {
      return this.isPortrait ? 'local-shelf local-shelf-portrait' : 'local-shelf'
    },
    localShelfStyle() {
      return this.isPortrait
        ? { flexDirection: 'row', flexWrap: 'wrap', alignContent: 'flex-start' }
        : { flexDirection: 'row' }
    },
    localFileCardStyle() {
      return this.isPortrait
        ? { width: '48%', height: '144px', marginRight: '2%', marginBottom: '12px', padding: '12px', flexShrink: 0 }
        : {}
    },
    localCardCoverStyle() {
      return this.isPortrait ? { height: '56px', borderRadius: '12px' } : {}
    },
    appsShelfStyle() {
      return this.isPortrait
        ? { flexDirection: 'row', flexWrap: 'wrap', alignContent: 'flex-start' }
        : { flexDirection: 'row' }
    },
    appCardStyle() {
      return this.isPortrait
        ? { width: '30%', height: '132px', marginRight: '3.3%', marginBottom: '12px', padding: '12px', flexShrink: 0 }
        : {}
    },
    fileDetailPanelClass() {
      return this.isPortrait ? 'file-detail-panel file-detail-panel-portrait' : 'file-detail-panel'
    },
    aboutBodyClass() {
      return this.isPortrait ? 'page-body about-body about-body-portrait' : 'page-body about-body'
    },
    aboutLeftClass() {
      return this.isPortrait ? 'about-left about-left-portrait' : 'about-left'
    },
    aboutRightPanelClass() {
      return this.isPortrait ? 'about-right-panel about-right-panel-portrait' : 'about-right-panel'
    },
    dialogCardStyle() {
      return this.isPortrait ? { width: '360px', padding: '16px' } : {}
    },
    movePickerStyle() {
      return this.isPortrait ? { width: '360px', height: '280px', padding: '16px' } : {}
    },
    topbarStyle() {
      return this.isPortrait ? { height: '56px', padding: '0 12px' } : {}
    },
    navSegmentStyle() {
      return this.isPortrait ? { height: '38px', padding: '2px' } : {}
    },
    navItemStyle() {
      return this.isPortrait
        ? { width: '64px', minWidth: '64px', height: '34px', padding: '0 4px', marginRight: '2px' }
        : {}
    },
    navLabelStyle() {
      return this.isPortrait ? { fontSize: '12px' } : {}
    },
    topbarIconStyle() {
      return this.isPortrait
        ? { width: '40px', height: '40px', borderRadius: '16px', marginLeft: '4px' }
        : {}
    },
    pathLabelStyle() {
      return this.isPortrait ? { fontSize: '11px', marginLeft: '6px' } : {}
    },
    entryCountStyle() {
      return this.isPortrait ? { fontSize: '11px', marginLeft: '4px' } : {}
    },
    isPendingSelfUpdate() {
      return !!this.pendingInstallInfo &&
        this.pendingInstallInfo.appid === HYPERFILE_APP_ID
    },
    appManagerEntries() {
      return this.installedApps || []
    }
  },
  methods: {
    onShow() {
      this.initializePage()
      if (this.page === 'app-store') this.refreshAppStore()
      
      if (this.page === 'about') this.checkAppUpdate()
    },
    onHide() {
      if (this.lastPathRestored) this.saveLastPath()
    },
    onUnload() {
      this.closeActiveTextInput()
      this.CancelRename()
    },
    onDestroy() {
      this.closeActiveTextInput()
      this.CancelRename()
    },
    closeActiveTextInput() {
      const session = this.activeTextInput
      this.activeTextInput = null
      if (session && typeof session.close === 'function') {
        try { session.close() } catch (e) {}
      }
    },
    async launchTextInput(config, onValue) {
      this.closeActiveTextInput()
      try {
        const session = await beginTextEdit(Object.assign({
          autofocus: true,
          showCursor: true,
          inputType: 'ZhCNPreferred',
          multiLinesEditVisible: false,
          confirmButtonDisabledOnTextEmpty: false,
          enterButtonText: '完成',
          placeholderColor: '#878A99'
        }, config || {}), (value, error) => {
          this.activeTextInput = null
          if (error) {
            this.showToast('输入失败：' + (error.message || error))
            return
          }
          if (value !== null && value !== undefined && typeof onValue === 'function') onValue(String(value))
        })
        this.activeTextInput = session
      } catch (e) {
        this.showToast('无法打开系统输入法：' + (e && e.message ? e.message : e))
      }
    },
    OpenPeerCodeEditor() {
      this.launchTextInput({
        text: this.peerCodeInput,
        placeholder: '请输入访问验证码',
        maxlength: 9,
        inputType: 'Number'
      }, value => { this.peerCodeInput = value })
    },
    OpenRenameEditor() {
      this.launchTextInput({
        text: this.renameValue,
        placeholder: '请输入新文件名',
        maxlength: 128,
        inputType: 'ZhCNPreferred'
      }, value => { this.renameValue = value })
    },
    initializePage() {
      if (this.initialLoadPromise) return this.initialLoadPromise
      console.log('[HyperFile][index] initializePage: begin')
      const task = withTimeout((async () => {
        // HyperApps shared runtime directories; mkdir is recursive and safe on every launch.
        await fs.mkdir('/userdisk/HyperApps_Root/bin')
        await fs.mkdir('/userdisk/HyperApps_Root/config/org.coratech.hyperfile')
        await fs.mkdir('/userdisk/HyperApps_Root/storage')
        await fs.mkdir('/userdisk/HyperApps_Root/temp')
        if (!this.firstLaunchResolved) {
          let completed = false
          try {
            let welcomeState = {}
            try {
              welcomeState = JSON.parse(String(await fs.readFile('/userdisk/HyperApps_Root/config/org.coratech.hyperfile/first-launch.json') || '{}'))
            } catch (e) {
              // Migrate the file written by the earlier shared-config layout.
              try {
                welcomeState = JSON.parse(String(await fs.readFile('/userdisk/HyperApps_Root/config/first-launch.json') || '{}'))
                await fs.writeFile('/userdisk/HyperApps_Root/config/org.coratech.hyperfile/first-launch.json', JSON.stringify(welcomeState))
              } catch (legacyError) {}
            }
            completed = welcomeState && welcomeState.completed === true
          } catch (e) {}
          this.page = completed ? 'local' : 'welcome'
          this.firstLaunchResolved = true
        }
        await fs.mkdir(UPLOAD_DIR)
        if (!this.lastPathRestored) {
          await this.restoreLastPath()
          this.lastPathRestored = true
        }
        console.log('[HyperFile][index] restored path:', this.currentPath)
        await Promise.all([this.refreshLocal(), this.refreshShare()])
        console.log('[HyperFile][index] initializePage: complete')
      })(), 20000, '页面数据加载')
      this.initialLoadPromise = task
      task.then(
        () => { if (this.initialLoadPromise === task) this.initialLoadPromise = null },
        (error) => {
          console.log('[HyperFile] 页面初始加载失败:', error)
          if (this.initialLoadPromise === task) this.initialLoadPromise = null
        }
      )
      return task
    },
    async finishFirstLaunch() {
      if (this.page !== 'welcome') return
      try {
        await fs.writeFile('/userdisk/HyperApps_Root/config/org.coratech.hyperfile/first-launch.json', JSON.stringify({ completed: true }))
      } catch (e) {
        this.showToast('无法保存首次启动状态：' + (e && e.message ? e.message : e))
        return
      }
      this.page = 'local'
      this.refreshLocal()
    },
    openNotifications() { $falcon.navTo('notifications') },
    switchPage(next) {
      const routePages = { 'app-store-settings': 'app-store-settings', 'app-update': 'app-update', 'app-update-settings': 'app-update-settings' }
      if (routePages[next]) { $falcon.navTo(routePages[next]); return }
      this.page = next
      if (next === 'local') this.refreshLocal()
      if (next === 'share') this.refreshShare()
      if (next === 'app-manager') this.refreshApps()
      if (next === 'app-store') this.refreshAppStore()
      if (next === 'app-store-settings') this.loadAppGallerySettings()
      if (next === 'about') this.checkAppUpdate()
    },
    showToast(message) {
      this.toast = message
      this.$page.setTimeout(() => { this.toast = '' }, 3000)
    },
    formatSize(size) {
      const value = Number(size) || 0
      if (value < 1024) return value + ' B'
      if (value < 1024 * 1024) return (value / 1024).toFixed(1) + ' KB'
      return (value / (1024 * 1024)).toFixed(1) + ' MB'
    },
    async restoreLastPath() {
      try {
        const raw = await fs.readFile(LAST_PATH_FILE)
        const state = JSON.parse(String(raw || ''))
        const path = normalizePath(state && state.path)
        await fs.readdir(path)
        this.currentPath = path
      } catch (e) {
        this.currentPath = '/'
      }
    },
    async saveLastPath() {
      try {
        await fs.mkdir(DATA_DIR)
        await fs.writeFile(LAST_PATH_FILE, JSON.stringify({ path: this.currentPath }))
      } catch (e) {
        console.log('[HyperFile] 保存上次目录失败:', e)
      }
    },
    async refreshLocal() {
      console.log('[HyperFile][index] refreshLocal: begin', this.currentPath)
      this.localLoading = true
      this.localError = ''
      try {
        const raw = await fs.readdir(this.currentPath, { withFileTypes: true })
        const result = []
        for (let i = 0; i < (raw || []).length; i++) {
          const item = raw[i]
          const name = item && item.name ? item.name : String(item || '')
          if (!name || name === '.' || name === '..') continue
          const path = item && item.path ? item.path : joinPath(this.currentPath, name)
          let directory = isDirectory(item)
          let size = 0
          try {
            const stat = await fs.stat(path)
            if (stat) {
              if (typeof stat.isDirectory === 'function') directory = stat.isDirectory()
              else if (typeof stat.isDirectory === 'boolean') directory = stat.isDirectory
              size = Number(stat.size) || 0
            }
          } catch (e) {}
          const dot = name.lastIndexOf('.')
          const extension = dot > 0 ? name.slice(dot + 1).toUpperCase() : ''
          result.push({ name, path, isDirectory: directory, size, extension })
        }
        result.sort((a, b) => {
          if (a.isDirectory !== b.isDirectory) return a.isDirectory ? -1 : 1
          return a.name.localeCompare(b.name)
        })
        this.entries = result
        if (this.selectedEntry) {
          const current = result.find(entry => entry.path === this.selectedEntry.path)
          this.selectedEntry = current || null
          if (!current) this.showFileActions = false
        }
        console.log('[HyperFile][index] refreshLocal: complete, entries=', result.length)
      } catch (e) {
        console.log('[HyperFile][index] refreshLocal: failed', e)
        this.entries = []
        this.localError = e && e.message ? e.message : String(e)
      } finally {
        this.localLoading = false
      }
    },
    goParent() {
      if (this.currentPath === '/') return
      let path = this.currentPath
      while (path.length > 1 && path.charAt(path.length - 1) === '/') path = path.slice(0, -1)
      const index = path.lastIndexOf('/')
      this.currentPath = index <= 0 ? '/' : path.slice(0, index)
      this.selectedEntry = null
      this.showFileActions = false
      this.saveLastPath()
      this.refreshLocal()
    },
    openLocalEntry(entry) {
      if (this.selectedEntry && this.selectedEntry.path === entry.path && this.showFileActions) {
        this.selectedEntry = null
        this.showFileActions = false
        return
      }
      this.selectedEntry = entry
      this.showFileActions = true
      this.fileDetailTab = 'open'
    },
    entryCardClass(entry) {
      const selected = this.selectedEntry && this.selectedEntry.path === entry.path
      return this.isPortrait
        ? (selected ? 'local-file-card local-file-card-portrait local-file-card-selected' : 'local-file-card local-file-card-portrait')
        : (selected ? 'local-file-card local-file-card-selected' : 'local-file-card')
    },
    OpenSelectedEntry() {
      const entry = this.selectedEntry
      if (!entry || !entry.path) return
      if (entry.isDirectory) {
        this.currentPath = normalizePath(entry.path)
        this.selectedEntry = null
        this.showFileActions = false
        this.saveLastPath()
        this.refreshLocal()
        return
      }
      if (this.textExtensions[entry.extension]) this.selectOpenWith('read')
      else if (this.imageExtensions[entry.extension]) this.selectOpenWith('image')
      else if (this.videoExtensions[entry.extension]) this.selectOpenWith('video')
      else if (entry.extension === 'AMR') this.selectOpenWith('amr')
      else if (entry.extension === 'SH') this.selectOpenWith('shell')
      else this.selectOpenWith('text-preview')
    },
    openReader(entry) {
      if (!entry || !entry.path) {
        this.showToast('文件路径无效')
        return
      }
      // 双通道传参：ReaderSession 共享存储 + Falcon 页面参数（BasePage 会保存 $page.options）
      setReaderTarget(entry.path, entry.name, null)
      $falcon.navTo('reader', { path: entry.path, name: entry.name })
    },
    OpenShelf() {
      $falcon.navTo('shelf')
    },
    openApp(app) {
      if (!app) return
      if (app.action === 'desktop') $falcon.navTo('desktop')
      else if (app.action === 'share') this.switchPage('share')
      else if (app.action === 'shelf') this.OpenShelf()
      else if (app.action === 'standalone-reader') $falcon.navTo('falcon://8026111800000011/shelf')
      else if (app.action === 'app-manager') this.switchPage('app-manager')
      else if (app.action === 'component-manager') this.switchPage('component-manager')
      else if (app.action === 'app-store') this.switchPage('app-store')
      // Legacy compatibility: keep handling old HyperMail entries, but do not expose a launcher.
    },
    openManagedAppDirectory(app) {
      if (!app || !app.appid) {
        this.showToast('应用目录无效')
        return
      }
      this.currentPath = MINIAPP_PACKAGE_DIR + '/' + app.appid
      this.selectedEntry = null
      this.showFileActions = false
      this.saveLastPath()
      this.switchPage('local')
    },
    openAppInstall() {
      this.switchPage('local')
      this.showToast('选择 AMR 文件，然后点击“安装 AMR 应用”')
    },
    managedEntryKey(app) {
      return app.appid
    },
    managedAppCardClass(app) {
      const selected = this.selectedManagedApp && this.managedEntryKey(this.selectedManagedApp) === this.managedEntryKey(app)
      return this.isPortrait
        ? (selected ? 'local-file-card local-file-card-portrait local-file-card-selected' : 'local-file-card local-file-card-portrait')
        : (selected ? 'local-file-card local-file-card-selected' : 'local-file-card')
    },
    managedEntryIcon(app) {
      return '/assets/icons/package.png'
    },
    managedEntryMeta(app) {
      return '版本 ' + (app.version || '未知')
    },
    selectManagedEntry(app) {
      if (this.selectedManagedApp && this.managedEntryKey(this.selectedManagedApp) === this.managedEntryKey(app)) {
        this.selectedManagedApp = null
        return
      }
      this.selectedManagedApp = app
      this.appManagerDetailTab = 'start'
    },
    async refreshApps() {
      this.appsLoading = true
      this.appsError = ''
      const selectedKey = this.selectedManagedApp
        ? this.managedEntryKey(this.selectedManagedApp)
        : null
      try {
        const native = await import('hyperfile_local_ops').then((m) => m.default || m)
        const result = await native.listApps()
        if (!result || !Array.isArray(result.apps)) throw new Error('应用列表格式无效')
        this.installedApps = result.apps
        if (selectedKey) {
          this.selectedManagedApp = this.appManagerEntries.find(app => this.managedEntryKey(app) === selectedKey) || null
        }
      } catch (e) {
        this.installedApps = []
        this.selectedManagedApp = null
        this.appsError = '读取应用列表失败：' + (e && e.message ? e.message : e)
      } finally {
        this.appsLoading = false
      }
    },
    async runComponentScript(script, timeoutMs) {
      const dir = '/userdisk/HyperFile_Data/components'
      await fs.mkdir(dir)
      const scriptPath = dir + '/component-manager-task.sh'
      await fs.writeFile(scriptPath, script)
      const native = await import('hyperfile_local_ops').then(m => m.default || m)
      const task = await native.runScript(scriptPath)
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
    componentAssetUrl(url) {
      const prefix = String(this.componentProxyPrefix || '').trim()
      return prefix ? prefix.replace(/\/+$/, '') + '/' + String(url) : url
    },
    async componentCurlCaOption() {
      const native = await import('hyperfile_local_ops').then(m => m.default || m)
      const caPath = await native.ensureCaBundle()
      return '--cacert ' + this.shellQuote(caPath)
    },
    async loadAppGallerySettings() {
      const path = '/userdisk/HyperApps_Root/config/org.coratech.hyperfile/apps-gallery.json'
      let settings = {}
      try { settings = JSON.parse(String(await fs.readFile(path) || '{}')) || {} } catch (e) {}
      if (!settings.channel && !Array.isArray(settings.proxies)) {
        // Migrate the accidentally shared Apps Gallery file into this app's namespace.
        try {
          settings = JSON.parse(String(await fs.readFile('/userdisk/HyperApps_Root/config/apps-gallery.json') || '{}')) || {}
        } catch (e) {}
      }
      if (!settings.channel && !Array.isArray(settings.proxies)) {
        try {
          const legacy = JSON.parse(String(await fs.readFile('/userdisk/HyperFile_Data/apps/settings.json') || '{}'))
          if (legacy.channel === 'dev') settings.channel = 'dev'
        } catch (e) {}
        try {
          const legacy = JSON.parse(String(await fs.readFile('/userdisk/HyperFile_Data/components/settings.json') || '{}'))
          if (legacy.proxyPrefix) settings.proxies = String(legacy.proxyPrefix).split(/\s+/).filter(Boolean)
        } catch (e) {}
      }
      this.appStoreChannel = settings.channel === 'dev' ? 'dev' : 'release'
      this.appStoreProxyPrefix = Array.isArray(settings.proxies) ? settings.proxies.join(' ') : String(settings.proxies || '')
      this.appStoreProxyPrefix = this.appStoreProxyPrefix.trim().replace(/\s+/g, ' ')
      // Keep downloads usable on first launch without requiring manual IME setup.
      if (!this.appStoreProxyPrefix) this.appStoreProxyPrefix = 'https://gh-proxy.com https://ghfast.top'
      this.componentProxyPrefix = this.appStoreProxyPrefix
      await this.saveAppGallerySettings(false)
    },
    async saveAppGallerySettings() {
      const dir = '/userdisk/HyperApps_Root/config/org.coratech.hyperfile'
      await fs.mkdir(dir)
      const proxies = String(this.appStoreProxyPrefix || '').trim().split(/\s+/).filter(Boolean)
      await fs.writeFile(dir + '/apps-gallery.json', JSON.stringify({ channel: this.appStoreChannel, proxies }))
    },
    async appStoreFetchFile(url, outputPath, timeoutMs) {
      const caOption = await this.componentCurlCaOption()
      const command = 'curl ' + caOption + ' --fail --location --silent --show-error --retry 2 --connect-timeout 15 --max-time ' + String(timeoutMs || 90) + ' --proto "=https" --tlsv1.2 --output ' + this.shellQuote(outputPath) + ' '
      const proxies = String(this.appStoreProxyPrefix || '').split(/\s+/).filter(Boolean)
      let script = '#!/bin/sh\nset -eu\n'
      for (let i = 0; i < proxies.length; i++) {
        const proxyUrl = proxies[i].replace(/\/+$/, '') + '/' + String(url)
        script += 'if ' + command + this.shellQuote(proxyUrl) + '; then exit 0; fi\n'
      }
      script += command + this.shellQuote(url) + '\n'
      await this.runComponentScript(script, (Number(timeoutMs) || 90) * 1000 * (proxies.length + 1) + 30000)
    },
    async setAppStoreChannel(channel) {
      const next = channel === 'dev' ? 'dev' : 'release'
      if (this.appStoreChannel === next) return
      this.appStoreChannel = next
      try { await this.saveAppGallerySettings() } catch (e) {
        this.appStoreError = '保存 Apps Gallery 设置失败：' + (e && e.message ? e.message : e)
        return
      }
      await this.refreshAppStore()
    },
    selectStoreApp(app) {
      this.appStoreSelected = app
      this.appStoreDetailTab = 'install'
      this.appStoreStatus = ''
    },
    async refreshAppStore() {
      if (this.appStoreLoading) return
      this.appStoreLoading = true
      this.appStoreError = ''
      this.appStoreStatus = ''
      try {
        const dir = '/userdisk/HyperFile_Data/apps'
        await fs.mkdir(dir)
        await this.loadAppGallerySettings()
        const registryBranch = 'feature/hyperapps-runtime'
        const registryPath = dir + '/registry.json'
        const registryUrl = 'https://raw.githubusercontent.com/yizigezi/hyperfile/' + registryBranch + '/apps/registry.json'
        await this.appStoreFetchFile(registryUrl, registryPath, 90)
        const registry = JSON.parse(String(await fs.readFile(registryPath) || '{}'))
        if (!Array.isArray(registry.repositories)) throw new Error('应用源索引格式无效')
        this.appStoreRepositories = registry.repositories.slice()
        const entries = []
        const installedSourcesPath = dir + '/installed-sources.json'
        try { this.appStoreInstalledSources = JSON.parse(String(await fs.readFile(installedSourcesPath) || '{}')) || {} }
        catch (e) { this.appStoreInstalledSources = {} }
        const commitCache = {}
        const getSourceCommit = async (ownerName, repoName, refName) => {
          const cacheKey = ownerName + '/' + repoName + ':' + refName
          if (commitCache[cacheKey]) return commitCache[cacheKey]
          const safeKey = (ownerName + '-' + repoName + '-' + refName).replace(/[^a-zA-Z0-9._-]/g, '_')
          const commitPath = dir + '/commit-' + safeKey + '.json'
          await this.appStoreFetchFile('https://api.github.com/repos/' + ownerName + '/' + repoName + '/commits/' + encodeURIComponent(refName), commitPath, 60)
          const commitData = JSON.parse(String(await fs.readFile(commitPath) || '{}'))
          if (!/^[a-f0-9]{40}$/i.test(String(commitData.sha || ''))) throw new Error('无法读取 ' + ownerName + '/' + repoName + ' 的提交号')
          commitCache[cacheKey] = String(commitData.sha).toLowerCase()
          return commitCache[cacheKey]
        }
        for (let i = 0; i < registry.repositories.length; i++) {
          const repoUrl = String(registry.repositories[i] || '')
          const match = repoUrl.match(/^https:\/\/github\.com\/([A-Za-z0-9_.-]+)\/([A-Za-z0-9_.-]+)\/?$/)
          if (!match) continue
          const owner = match[1]
          const repo = match[2]
          if (owner.toLowerCase() === 'coratech-wear' && repo.toLowerCase() === 'hyperapps-repo') {
            if (this.appStoreChannel !== 'release') continue;
            const indexPath = dir + '/hyperapps-index.json'
            await this.appStoreFetchFile('https://raw.githubusercontent.com/' + owner + '/' + repo + '/main/index.json', indexPath, 90)
            const index = JSON.parse(String(await fs.readFile(indexPath) || '{}'))
            if (!Array.isArray(index.apps)) throw new Error('普通应用索引 apps 字段无效')
            const indexCommit = await getSourceCommit(owner, repo, 'main')
            for (let j = 0; j < index.apps.length; j++) {
              const item = index.apps[j]
              if (!item || !/^[a-z0-9][a-z0-9._-]*$/.test(String(item.id || '')) ||
                  !/^[0-9]{16}$/.test(String(item.appid || '')) ||
                  item.platform !== 'youdao-x5' || item.arch !== 'armv7hf' ||
                  !/^apps\/[a-z0-9][a-z0-9._-]*\/[^/]+\.zip$/.test(String(item.package || '')) ||
                  !/^[a-fA-F0-9]{64}$/.test(String(item.sha256 || '')) || !(Number(item.size) > 0)) continue
              entries.push({
                key: owner + '/' + repo + ':' + item.id + ':' + item.version,
                id: item.id, name: String(item.name || item.id), description: String(item.description || ''),
                appid: String(item.appid), version: String(item.version || ''), channel: '',
                sourceType: 'index', repository: owner + '/' + repo,
                packagePath: item.package, sha256: String(item.sha256).toLowerCase(), size: Number(item.size),
                packageUrl: 'https://raw.githubusercontent.com/' + owner + '/' + repo + '/main/' + item.package,
                sourceCommit: indexCommit, sourceRef: 'main',
                installed: false
              })
            }
          } else if (this.appStoreChannel === 'dev') {
            const releasesPath = dir + '/' + repo + '-releases.json'
            await this.appStoreFetchFile('https://api.github.com/repos/' + owner + '/' + repo + '/releases?per_page=30', releasesPath, 90)
            const releases = JSON.parse(String(await fs.readFile(releasesPath) || '[]'))
            if (!Array.isArray(releases)) throw new Error(repo + ' Releases 响应格式无效')
            for (let j = 0; j < releases.length; j++) {
              const release = releases[j]
              if (!release || release.draft || !release.prerelease || this.appStoreChannel !== 'dev') continue
              const assets = Array.isArray(release.assets) ? release.assets : []
              const manifestAsset = assets.find(asset => asset.name === 'release-manifest.json')
              const checksumAsset = assets.find(asset => asset.name === 'SHA256SUMS')
              const amrAssets = assets.filter(asset => /\.amr$/i.test(String(asset.name || '')))
              if (!manifestAsset || !checksumAsset || amrAssets.length !== 1) continue
              entries.push({
                key: owner + '/' + repo + ':' + release.tag_name,
                id: repo, name: release.name || repo, description: String(release.body || '').slice(0, 220),
                appid: '8026111800000001', version: String(release.tag_name || ''), channel: release.prerelease ? 'dev' : 'stable',
                sourceType: 'release', repository: owner + '/' + repo,
                packageUrl: amrAssets[0].browser_download_url,
                packageName: amrAssets[0].name,
                manifestUrl: manifestAsset.browser_download_url,
                checksumUrl: checksumAsset.browser_download_url,
                publishedAt: release.published_at || '',
                sourceCommit: '', sourceRef: String(release.tag_name || ''),
                installed: false
              })
            }
            const newestEntry = entries.find(item => item.repository === owner + '/' + repo && item.sourceType === 'release')
            if (newestEntry) newestEntry.sourceCommit = await getSourceCommit(owner, repo, newestEntry.sourceRef)
          }
        }
                if (this.appStoreChannel === 'dev') {
  // Built-in components are distributed through the same Apps Gallery list.
          const componentRegistryBranch = 'feature/hyperapps-runtime'
          const componentRegistryPath = dir + '/components-registry.json'
          await this.appStoreFetchFile('https://raw.githubusercontent.com/yizigezi/hyperfile/' + componentRegistryBranch + '/components/registry.json', componentRegistryPath, 90)
          const componentRegistry = JSON.parse(String(await fs.readFile(componentRegistryPath) || '{}'))
          const components = Array.isArray(componentRegistry.components) ? componentRegistry.components : []
          // Migrate the previous component manager's install record into the shared Apps Gallery registry.
          try {
            const legacyRecord = JSON.parse(String(await fs.readFile('/userdisk/HyperFile_Data/components/installed.json') || '{}')) || {}
            const legacyComponent = components.find(item => item && item.id === legacyRecord.id)
            if (legacyComponent && legacyRecord.commit && !this.appStoreInstalledSources[String(legacyComponent.appId)]) {
              this.appStoreInstalledSources[String(legacyComponent.appId)] = {
                repository: 'yizigezi/hyperfile',
                commit: String(legacyRecord.commit).toLowerCase(),
                ref: String(legacyRecord.tag || ''),
                installedAt: legacyRecord.installedAt || ''
              }
              await fs.writeFile(installedSourcesPath, JSON.stringify(this.appStoreInstalledSources))
            }
          } catch (e) {}
          for (let j = 0; j < components.length; j++) {
            const component = components[j]
            if (!component || !/^[a-z0-9][a-z0-9._-]*$/i.test(String(component.id || '')) ||
                !/^[0-9]{16}$/.test(String(component.appId || '')) ||
                !Array.isArray(component.platforms) || component.platforms.indexOf('youdao-x5') < 0 ||
                !Array.isArray(component.architectures) || component.architectures.indexOf('armv7hf') < 0) continue
            const tag = this.appStoreChannel === 'dev' ? component.latestDevTag : component.latestStableTag
            const commit = String(this.appStoreChannel === 'dev' ? component.latestDevCommit || '' : component.latestStableCommit || '').toLowerCase()
            if (!tag || !/^[a-f0-9]{40}$/.test(commit)) continue
            const packageName = String(component.packageAsset || '')
            if (!/^[^/]+\.amr$/i.test(packageName)) continue
            const releaseBase = 'https://github.com/yizigezi/hyperfile/releases/download/' + encodeURIComponent(tag) + '/'
            entries.push({
              key: 'component:' + component.id,
              id: String(component.id),
              name: String(component.name || component.id),
              description: String(component.description || ''),
              appid: String(component.appId),
              version: String(tag),
              channel: this.appStoreChannel === 'dev' ? 'dev' : 'stable',
              sourceType: 'component',
              repository: 'yizigezi/hyperfile',
              packageName,
              packageUrl: releaseBase + packageName,
              manifestUrl: releaseBase + 'release-manifest.json',
              checksumUrl: releaseBase + 'SHA256SUMS',
              sourceCommit: commit,
              sourceRef: tag,
              componentId: String(component.id),
              installed: false
            })
          }
          }
        entries.sort((a, b) => String(b.publishedAt || '').localeCompare(String(a.publishedAt || '')))
        const native = await import('hyperfile_local_ops').then(m => m.default || m)
        const listed = await native.listApps()
        const installed = Array.isArray(listed) ? listed : (listed && Array.isArray(listed.apps) ? listed.apps : [])
        for (let i = 0; i < entries.length; i++) {
          entries[i].installed = installed.some(app => String(app.appid || app.appId || '') === String(entries[i].appid || ''))
          const sourceRecord = this.appStoreInstalledSources[String(entries[i].appid || '')]
          entries[i].installedCommit = sourceRecord && sourceRecord.repository === entries[i].repository ? String(sourceRecord.commit || '') : ''
          entries[i].updateState = !entries[i].installed ? 'not-installed' : (!entries[i].installedCommit || !entries[i].sourceCommit ? 'unknown' : (entries[i].installedCommit === entries[i].sourceCommit ? 'current' : 'available'))
        }
        this.appStoreEntries = entries
        const previous = this.appStoreSelected && this.appStoreSelected.key
        this.appStoreSelected = entries.find(item => item.key === previous) || (entries.length ? entries[0] : null)
        if (!entries.length) this.appStoreStatus = this.appStoreChannel === 'dev' ? '当前没有可用的 Nightly 版本' : '当前没有通过审核并合并到应用仓库的 Release 版本'
      } catch (e) {
        this.appStoreError = '读取应用源失败：' + (e && e.message ? e.message : e)
        this.appStoreEntries = []
        this.appStoreSelected = null
      } finally {
        this.appStoreLoading = false
      }
    },
    async installStoreApp() {
      let noticeId = null
      const app = this.appStoreSelected
      if (!app || this.appStoreInstalling) return
      this.appStoreInstalling = true
      this.appStoreError = ''
      this.appStoreStatus = '正在准备下载…'
      const dir = '/userdisk/HyperFile_Data/apps'
      try {
        if (!app.sourceCommit && app.sourceType === 'release') {
          const repoParts = String(app.repository || '').split('/')
          if (repoParts.length !== 2 || !app.sourceRef) throw new Error('应用来源提交信息缺失')
          const commitPath = dir + '/install-commit-' + String(app.id || 'app').replace(/[^a-zA-Z0-9._-]/g, '_') + '.json'
          await this.appStoreFetchFile('https://api.github.com/repos/' + repoParts[0] + '/' + repoParts[1] + '/commits/' + encodeURIComponent(app.sourceRef), commitPath, 60)
          const commitData = JSON.parse(String(await fs.readFile(commitPath) || '{}'))
          if (!/^[a-f0-9]{40}$/i.test(String(commitData.sha || ''))) throw new Error('无法解析应用 Release 对应的提交号')
          app.sourceCommit = String(commitData.sha).toLowerCase()
        }
        noticeId = await addNotification({ title: '安装应用：' + (app.name || app.id), message: '正在准备下载…', progress: 3 })
        const native = await import('hyperfile_local_ops').then(m => m.default || m)
        const safeName = String(app.id || 'app').replace(/[^a-zA-Z0-9._-]/g, '_')
        const localPath = dir + '/' + safeName + '-' + String(app.version || 'latest').replace(/[^a-zA-Z0-9._-]/g, '_') + '.amr'
        if (app.sourceType === 'index') {
          if (!app.packageUrl || !app.sha256 || !(app.size > 0) || !/^[0-9]{16}$/.test(app.appid)) throw new Error('应用索引元数据不完整')
          await updateNotification(noticeId, { message: '正在下载应用安装包…', progress: 15 })
          await this.appStoreFetchFile(app.packageUrl, localPath, 180)
          await updateNotification(noticeId, { message: '下载完成，正在校验大小与 SHA256…', progress: 58 })
          const fileName = localPath.slice(localPath.lastIndexOf('/') + 1)
          const script = '#!/bin/sh\nset -eu\ncd ' + this.shellQuote(dir) + '\n' +
            'ACTUAL_SIZE="$(wc -c < ' + this.shellQuote(fileName) + ' | tr -d " ")"\n' +
            '[ "$ACTUAL_SIZE" = ' + this.shellQuote(String(app.size)) + ' ] || { echo "包大小校验失败"; exit 1; }\n' +
            'echo ' + this.shellQuote(app.sha256 + '  ' + fileName) + ' | sha256sum -c -\n'
          await this.runComponentScript(script, 180000)
          const packageInfo = await native.amrInfo(localPath)
          if (!packageInfo || String(packageInfo.appid || '') !== app.appid) throw new Error('AMR 内部 App ID 与应用索引不一致')
          if (packageInfo.version && String(packageInfo.version) !== String(app.version)) throw new Error('AMR 内部版本与应用索引不一致')
        } else if (app.sourceType === 'component') {
          const manifestPath = dir + '/' + safeName + '-release-manifest.json'
          const checksumPath = dir + '/' + safeName + '-SHA256SUMS'
          await updateNotification(noticeId, { message: '正在下载组件清单…', progress: 10 })
          await this.appStoreFetchFile(app.manifestUrl, manifestPath, 90)
          await updateNotification(noticeId, { message: '正在下载校验文件…', progress: 25 })
          await this.appStoreFetchFile(app.checksumUrl, checksumPath, 90)
          const manifest = JSON.parse(String(await fs.readFile(manifestPath) || '{}'))
          const expectedChannel = this.appStoreChannel === 'dev' ? 'dev' : 'stable'
          if (manifest.id !== app.componentId || String(manifest.appId) !== app.appid ||
              manifest.channel !== expectedChannel ||
              !Array.isArray(manifest.platform) || manifest.platform.indexOf('youdao-x5') < 0 ||
              !Array.isArray(manifest.architecture) || manifest.architecture.indexOf('armv7hf') < 0 ||
              !manifest.build || String(manifest.build.commit || '').toLowerCase() !== String(app.sourceCommit).toLowerCase() ||
              String(manifest.package && manifest.package.asset || app.packageName) !== app.packageName) throw new Error('组件身份、通道或设备信息不匹配')
          await updateNotification(noticeId, { message: '正在下载组件安装包…', progress: 48 })
          await this.appStoreFetchFile(app.packageUrl, localPath, 180)
          await updateNotification(noticeId, { message: '正在校验组件 SHA256…', progress: 65 })
          const fileName = localPath.slice(localPath.lastIndexOf('/') + 1)
          const script = '#!/bin/sh\nset -eu\ncd ' + this.shellQuote(dir) + '\n' +
            'grep -F ' + this.shellQuote(app.packageName) + ' ' + this.shellQuote(checksumPath) + ' >/dev/null || { echo "校验文件缺少安装包记录"; exit 1; }\n' +
            'EXPECTED="$(awk -v f=' + this.shellQuote(app.packageName) + ' \'$2 == f {print $1; exit}\' ' + this.shellQuote(checksumPath) + ')"\n' +
            '[ -n "$EXPECTED" ] || { echo "SHA256 记录缺失"; exit 1; }\n' +
            'echo "$EXPECTED  ' + fileName + '" | sha256sum -c -\n'
          await this.runComponentScript(script, 180000)
          const packageInfo = await native.amrInfo(localPath)
          if (!packageInfo || String(packageInfo.appid || '') !== app.appid) throw new Error('AMR 内部 App ID 与组件清单不一致')
        } else {
          const manifestPath = dir + '/release-manifest.json'
          const checksumPath = dir + '/SHA256SUMS'
          await updateNotification(noticeId, { message: '正在下载 Release 清单…', progress: 10 })
          await this.appStoreFetchFile(app.manifestUrl, manifestPath, 90)
          await updateNotification(noticeId, { message: '正在下载校验文件…', progress: 25 })
          await this.appStoreFetchFile(app.checksumUrl, checksumPath, 90)
          await updateNotification(noticeId, { message: '正在检查 Release 清单…', progress: 40 })
          const manifest = JSON.parse(String(await fs.readFile(manifestPath) || '{}'))
          if (manifest.schemaVersion !== 1 || manifest.id !== app.id || String(manifest.appid || '') !== '8026111800000001' ||
              manifest.tag !== app.version || manifest.channel !== (this.appStoreChannel === 'dev' ? 'dev' : 'stable') ||
              manifest.platform !== 'youdao-x5' || manifest.arch !== 'armv7hf' ||
              !/^[a-fA-F0-9]{64}$/.test(String(manifest.sha256 || '')) || !(Number(manifest.size) > 0) ||
              !/^[^/]+\.amr$/i.test(String(manifest.package || ''))) throw new Error('测试版应用清单校验失败，已拒绝安装')
          const assetUrl = app.packageUrl
          const packageName = String(manifest.package)
          if (packageName !== app.packageName) throw new Error('Release 安装包名称与清单不一致')
          await updateNotification(noticeId, { message: '正在下载应用安装包…', progress: 48 })
          await this.appStoreFetchFile(assetUrl, localPath, 180)
          await updateNotification(noticeId, { message: '下载完成，正在校验大小与 SHA256…', progress: 65 })
          const fileName = localPath.slice(localPath.lastIndexOf('/') + 1)
          const script = '#!/bin/sh\nset -eu\ncd ' + this.shellQuote(dir) + '\n' +
            'ACTUAL_SIZE="$(wc -c < ' + this.shellQuote(fileName) + ' | tr -d " ")"\n' +
            '[ "$ACTUAL_SIZE" = ' + this.shellQuote(String(manifest.size)) + ' ] || { echo "包大小校验失败"; exit 1; }\n' +
            'grep -F ' + this.shellQuote(manifest.sha256 + '  ' + packageName) + ' ' + this.shellQuote(checksumPath) + ' >/dev/null || { echo "校验文件与清单不匹配"; exit 1; }\n' +
            'echo ' + this.shellQuote(manifest.sha256 + '  ' + fileName) + ' | sha256sum -c -\n'
          await this.runComponentScript(script, 180000)
          const packageInfo = await native.amrInfo(localPath)
          if (!packageInfo || String(packageInfo.appid || '') !== String(manifest.appid)) throw new Error('AMR 内部 App ID 与 Release 清单不一致')
          if (packageInfo.version && String(packageInfo.version) !== String(manifest.version)) throw new Error('AMR 内部版本与 Release 清单不一致')
          app.appid = String(manifest.appid)
        }
        await updateNotification(noticeId, { message: '校验通过，正在调用系统安装器…', progress: 85 })
        this.appStoreStatus = '校验通过，正在调用系统安装器…'
        const task = await native.installAmr(localPath)
        const deadline = Date.now() + 300000
        while (Date.now() < deadline) {
          const result = await native.taskStatus(task.taskId)
          if (!result.running) {
            if (Number(result.exitCode) !== 0) throw new Error(String(result.output || '系统安装器执行失败'))
            this.appStoreStatus = '安装完成'
            if (app.sourceCommit) {
              const sourcePath = dir + '/installed-sources.json'
              try {
                // 首次从应用源安装时，记录文件尚不存在；先判断文件是否存在再读取。
                let sourceRecords = {}
                if (await fs.exists(sourcePath)) {
                  const sourceText = await fs.readFile(sourcePath)
                  const parsed = JSON.parse(String(sourceText || '{}'))
                  if (parsed && typeof parsed === 'object' && !Array.isArray(parsed)) {
                    sourceRecords = parsed
                  }
                }
                sourceRecords[String(app.appid)] = {
                  repository: app.repository,
                  commit: app.sourceCommit,
                  ref: app.sourceRef || '',
                  installedAt: new Date().toISOString()
                }
                await fs.writeFile(sourcePath, JSON.stringify(sourceRecords))
                this.appStoreInstalledSources = sourceRecords
              } catch (sourceError) {
                // 应用安装器已返回成功，来源记录失败不能再把安装误报为失败。
                console.warn('[HyperFile][app-store] installed-sources.json write failed:', sourceError)
                this.appStoreStatus = '安装完成（来源记录保存失败）'
              }
            }
            await completeNotification(noticeId, '应用安装完成')
            this.showToast(app.name + ' 安装完成')
            await this.refreshApps()
            await this.refreshAppStore()
            return
          }
          await new Promise(resolve => setTimeout(resolve, 500))
        }
        throw new Error('安装任务超时')
      } catch (e) {
        this.appStoreError = '安装失败：' + (e && e.message ? e.message : e)
        if (noticeId) await completeNotification(noticeId, this.appStoreError, true)
      } finally {
        this.appStoreInstalling = false
      }
    },
    async uninstallStoreApp() {
      const app = this.appStoreSelected
      if (!app || !app.installed || this.appStoreInstalling) return
      this.appStoreInstalling = true
      try {
        const native = await import('hyperfile_local_ops').then(m => m.default || m)
        const task = await native.uninstallApp(String(app.appid))
        const deadline = Date.now() + 180000
        while (Date.now() < deadline) {
          const result = await native.taskStatus(task.taskId)
          if (!result.running) {
            if (Number(result.exitCode) !== 0) throw new Error(String(result.output || '系统卸载器执行失败'))
            const sourcePath = '/userdisk/HyperFile_Data/apps/installed-sources.json'
            try {
              const records = JSON.parse(String(await fs.readFile(sourcePath) || '{}')) || {}
              delete records[String(app.appid)]
              await fs.writeFile(sourcePath, JSON.stringify(records))
              this.appStoreInstalledSources = records
            } catch (e) {}
            if (app.sourceType === 'component') {
              try {
                const legacyPath = '/userdisk/HyperFile_Data/components/installed.json'
                const legacy = JSON.parse(String(await fs.readFile(legacyPath) || '{}')) || {}
                if (legacy.id === app.componentId) await fs.rm(legacyPath)
              } catch (e) {}
            }
            this.showToast(app.name + ' 已卸载')
            await this.refreshApps()
            await this.refreshAppStore()
            return
          }
          await new Promise(resolve => setTimeout(resolve, 500))
        }
        throw new Error('卸载任务超时')
      } catch (e) {
        this.appStoreError = '卸载失败：' + (e && e.message ? e.message : e)
      } finally {
        this.appStoreInstalling = false
      }
    },
    async refreshComponents() {
      this.componentLoading = true
      this.componentError = ''
      this.componentStatus = ''
      try {
        const dir = '/userdisk/HyperFile_Data/components'
        const registryPath = dir + '/registry.json'
        const settingsPath = dir + '/settings.json'
        await fs.mkdir(dir)
        try {
          const settings = JSON.parse(String(await fs.readFile(settingsPath) || '{}'))
          this.componentProxyPrefix = String(settings.proxyPrefix || '')
        } catch (e) { this.componentProxyPrefix = '' }
        await this.loadComponentSettings()
        const registryBranch = this.updateChannel === 'dev' ? 'feature/component-ecosystem' : 'master'
        const registryUrl = 'https://raw.githubusercontent.com/yizigezi/hyperfile/' + registryBranch + '/components/registry.json'
        const caOption = await this.componentCurlCaOption()
        const command = 'curl ' + caOption + ' --fail --location --silent --show-error --retry 2 --connect-timeout 15 --max-time 90 --proto "=https" --tlsv1.2 --output ' + this.shellQuote(registryPath) + ' '
        const primary = this.componentAssetUrl(registryUrl)
        let script = '#!/bin/sh\nset -eu\n'
        if (primary !== registryUrl) script += 'if ! ' + command + this.shellQuote(primary) + '; then\n  ' + command + this.shellQuote(registryUrl) + '\nfi\n'
        else script += command + this.shellQuote(registryUrl) + '\n'
        await this.runComponentScript(script, 120000)
        const registry = JSON.parse(String(await fs.readFile(registryPath) || '{}'))
        const component = Array.isArray(registry.components) ? registry.components.find(item => item.id === 'hyperfile.video-player') : null
        const latestComponentCommit = component && String(this.updateChannel === 'dev' ? component.latestDevCommit || '' : component.latestStableCommit || '').toLowerCase()
        const installedComponentPath = dir + '/installed.json'
        let installedComponent = {}
        try { installedComponent = JSON.parse(String(await fs.readFile(installedComponentPath) || '{}')) || {} } catch (e) { installedComponent = {} }
        this.componentInstalledCommit = String(installedComponent.commit || '').toLowerCase()
        this.componentUpdateState = !this.componentInstalled ? 'not-installed' : (!this.componentInstalledCommit || !latestComponentCommit ? 'unknown' : (this.componentInstalledCommit === latestComponentCommit ? 'current' : 'available'))
        const tag = component && (this.updateChannel === 'dev' ? component.latestDevTag : component.latestStableTag)
        this.componentReleases = tag ? [{
          id: tag, tag_name: tag, commit: latestComponentCommit, name: (this.updateChannel === 'dev' ? '开发版 · ' : '稳定版 · ') + tag, published_at: component.updatedAt || '',
          assets: ['HyperVideoPlayer.amr', 'release-manifest.json', 'SHA256SUMS'].map(name => ({
            name,
            browser_download_url: 'https://github.com/yizigezi/hyperfile/releases/download/' + encodeURIComponent(tag) + '/' + name
          }))
        }] : []
        const native = await import('hyperfile_local_ops').then(m => m.default || m)
        const result = await native.listApps()
        const apps = Array.isArray(result) ? result : (result && Array.isArray(result.apps) ? result.apps : [])
        this.componentInstalled = apps.some(app => String(app.appid || app.appId || '') === '8026111800000010')
        this.componentUpdateState = !this.componentInstalled ? 'not-installed' : (!this.componentInstalledCommit || !latestComponentCommit ? 'unknown' : (this.componentInstalledCommit === latestComponentCommit ? 'current' : 'available'))
        this.componentSelected = this.componentReleases.length ? this.componentReleases[0] : null
        if (!this.componentReleases.length) this.componentStatus = '当前通道没有可用的视频播放器组件'
      } catch (e) {
        this.componentError = '读取组件列表失败：' + (e && e.message ? e.message : e)
      } finally { this.componentLoading = false }
    },
    selectComponentRelease(release) {
      this.componentSelected = release
      this.componentDetailTab = 'install'
    },
    async loadComponentSettings() {
      const dir = '/userdisk/HyperApps_Root/config/org.coratech.hyperfile'
      await fs.mkdir(dir)
      try {
        let settings = {}
        try {
          settings = JSON.parse(String(await fs.readFile(dir + '/components.json') || '{}'))
        } catch (e) {
          // One-time migration from the previous HyperFile data layout.
          try {
            settings = JSON.parse(String(await fs.readFile('/userdisk/HyperFile_Data/components/settings.json') || '{}'))
            await fs.writeFile(dir + '/components.json', JSON.stringify(settings))
          } catch (legacyError) {}
        }
        this.componentProxyPrefix = String(settings.proxyPrefix || this.componentProxyPrefix || '')
      } catch (e) { this.componentProxyPrefix = '' }
      try {
        let settings = {}
        try {
          settings = JSON.parse(String(await fs.readFile(dir + '/update-settings.json') || '{}'))
        } catch (e) {
          // Migrate the old update channel preference into the app namespace.
          try {
            settings = JSON.parse(String(await fs.readFile('/userdisk/HyperFile_Data/update-settings.json') || '{}'))
            await fs.writeFile(dir + '/update-settings.json', JSON.stringify(settings))
          } catch (legacyError) {}
        }
        this.updateChannel = settings.channel === 'dev' ? 'dev' : 'stable'
      } catch (e) { this.updateChannel = 'stable' }
    },
    async setUpdateChannel(channel) {
      const next = channel === 'dev' ? 'dev' : 'stable'
      if (this.updateChannel === next) return
      this.updateChannel = next
      this.updateStatus = 'idle'
      this.appUpdateManifest = null
      this.appUpdateStatus = ''
      try {
        const dir = '/userdisk/HyperApps_Root/config/org.coratech.hyperfile'
        await fs.mkdir(dir)
        await fs.writeFile(dir + '/update-settings.json', JSON.stringify({ channel: next }))
        this.showToast('已切换到' + (next === 'dev' ? '开发版' : '稳定版') + '通道')
      } catch (e) {
        this.updateStatus = 'error'
        this.appUpdateStatus = '保存更新通道失败：' + (e && e.message ? e.message : e)
        return
      }
      this.checkAppUpdate()
    },
    async checkAppUpdate() {
      if (this.appUpdateChecking || this.updateStatus === 'available' || this.updateStatus === 'current') return
      this.appUpdateChecking = true
      this.updateStatus = 'checking'
      try {
        await this.loadComponentSettings()
        const dir = '/userdisk/HyperFile_Data/updates'
        await fs.mkdir(dir)
        const manifestPath = dir + '/release-manifest.json'
        const caOption = await this.componentCurlCaOption()
        const channelTag = 'E7PRO-CHANNEL'
        const url = 'https://github.com/CoraTech-Wear/hyperfile-e7pro/releases/download/' + channelTag + '/release-manifest-e7pro.json'
        const command = 'curl ' + caOption + ' --fail --location --silent --show-error --retry 2 --connect-timeout 15 --max-time 60 --proto "=https" --tlsv1.2 --output ' + this.shellQuote(manifestPath) + ' '
        const primary = this.componentAssetUrl(url)
        let script = '#!/bin/sh\nset -eu\n'
        if (primary !== url) script += 'if ! ' + command + this.shellQuote(primary) + '; then\n  ' + command + this.shellQuote(url) + '\nfi\n'
        else script += command + this.shellQuote(url) + '\n'
        await this.runComponentScript(script, 90000)
        const manifest = JSON.parse(String(await fs.readFile(manifestPath) || '{}'))
        if (String(manifest.appid || '') !== HYPERFILE_APP_ID || !manifest.commit || manifest.channel !== 'e7pro' || manifest.target !== 'e7pro' || manifest.libc !== 'uclibc-ng' || manifest.asset !== 'HyperFile-E7Pro.amr') throw new Error('E7 Pro 更新清单身份、目标平台或提交号无效')
        this.appUpdateManifest = manifest
        const localCommit = String(this.buildCommit || '').toLowerCase()
        const remoteCommit = String(manifest.commit || '').toLowerCase()
        this.updateStatus = localCommit && (remoteCommit === localCommit || remoteCommit.indexOf(localCommit) === 0) ? 'current' : 'available'
        if (this.updateStatus === 'available') {
          this.appUpdateStatus = '已找到 ' + channelTag + ' 更新，可以下载并安装。'
        } else {
          this.appUpdateStatus = '当前已是最新版本。'
        }
      } catch (e) {
        this.updateStatus = 'error'
        this.appUpdateStatus = '检查更新失败：' + (e && e.message ? e.message : e)
      } finally { this.appUpdateChecking = false }
    },
    async downloadAndInstallAppUpdate() {
      if (this.appUpdateInstalling || !this.appUpdateManifest) return
      this.appUpdateInstalling = true
      this.appUpdateStatus = '正在下载并校验…'
      const dir = '/userdisk/HyperFile_Data/updates'
      const amrPath = dir + '/HyperFile-E7Pro.amr'
      const manifestPath = dir + '/release-manifest-e7pro.json'
      const sumsPath = dir + '/SHA256SUMS-E7PRO'
      try {
        const channelTag = 'E7PRO-CHANNEL'
        const base = 'https://github.com/CoraTech-Wear/hyperfile-e7pro/releases/download/' + channelTag + '/'
        const urls = [base + 'release-manifest-e7pro.json', base + 'HyperFile-E7Pro.amr', base + 'SHA256SUMS-E7PRO']
        const outputs = [manifestPath, amrPath, sumsPath]
        const caOption = await this.componentCurlCaOption()
        let script = '#!/bin/sh\nset -eu\n'
        for (let i = 0; i < urls.length; i++) {
          const command = 'curl ' + caOption + ' --fail --location --silent --show-error --retry 2 --connect-timeout 15 --max-time 300 --proto "=https" --tlsv1.2 --output ' + this.shellQuote(outputs[i]) + ' '
          const proxied = this.componentAssetUrl(urls[i])
          if (proxied !== urls[i]) script += 'if ! ' + command + this.shellQuote(proxied) + '; then\n  ' + command + this.shellQuote(urls[i]) + '\nfi\n'
          else script += command + this.shellQuote(urls[i]) + '\n'
        }
        script += 'cd ' + this.shellQuote(dir) + '\nsha256sum -c SHA256SUMS\n'
        await this.runComponentScript(script, 360000)
        const manifest = JSON.parse(String(await fs.readFile(manifestPath) || '{}'))
        if (String(manifest.appid || '') !== HYPERFILE_APP_ID || String(manifest.commit || '') !== String(this.appUpdateManifest.commit || '') || manifest.asset !== 'HyperFile-E7Pro.amr' || manifest.channel !== 'e7pro' || manifest.target !== 'e7pro' || manifest.libc !== 'uclibc-ng') throw new Error('E7 Pro 更新包与清单不匹配')
        this.appUpdateStatus = '正在启动自更新器…'
        const native = await import('hyperfile_local_ops').then(m => m.default || m)
        const task = await native.updateAmr(amrPath)
        this.showToast('HyperFile 自更新已启动')
        this.showTaskResult(native, task.taskId, 'HyperFile 自更新')
      } catch (e) {
        this.appUpdateStatus = '更新失败：' + (e && e.message ? e.message : e)
        this.showToast(this.appUpdateStatus)
      } finally { this.appUpdateInstalling = false }
    },
    async saveComponentProxy() {
      try {
        const dir = '/userdisk/HyperFile_Data/components'
        await fs.mkdir(dir)
        await fs.writeFile(dir + '/settings.json', JSON.stringify({ proxyPrefix: this.componentProxyPrefix.trim() }))
        this.showToast('组件下载源已保存')
      } catch (e) { this.componentError = '保存下载源失败：' + (e && e.message ? e.message : e) }
    },
    async installSelectedComponent() {
      let noticeId = null
      const release = this.componentSelected
      if (!release || this.componentInstalling) return
      const assets = release.assets || []
      const findAsset = name => assets.find(asset => asset.name === name)
      const amr = findAsset('HyperVideoPlayer.amr')
      const manifest = findAsset('release-manifest.json')
      const sums = findAsset('SHA256SUMS')
      if (!amr || !manifest || !sums) { this.componentError = 'Release 缺少安装包或校验文件'; return }
      this.componentInstalling = true
      this.componentError = ''
      this.componentStatus = '正在下载组件及校验文件…'
      try {
        noticeId = await addNotification({ title: '安装' + 'Video Player' + '组件', message: '正在下载组件文件…', progress: 5 })
        const dir = '/userdisk/HyperFile_Data/components'
        const amrPath = dir + '/HyperVideoPlayer.amr'
        const manifestPath = dir + '/release-manifest.json'
        const sumsPath = dir + '/SHA256SUMS'
        const urls = [manifest.browser_download_url, amr.browser_download_url, sums.browser_download_url]
        const outputs = [manifestPath, amrPath, sumsPath]
        const caOption = await this.componentCurlCaOption()
        for (let i = 0; i < urls.length; i++) {
          await updateNotification(noticeId, { message: '正在下载 ' + ['release-manifest.json', 'HyperVideoPlayer.amr', 'SHA256SUMS'][i] + '（' + (i + 1) + '/3）', progress: 10 + i * 22 })
          const primary = this.componentAssetUrl(urls[i])
          const command = 'curl ' + caOption + ' --fail --location --silent --show-error --retry 2 --connect-timeout 15 --max-time 180 --proto "=https" --tlsv1.2 --output ' + this.shellQuote(outputs[i]) + ' '
          let downloadScript = '#!/bin/sh\nset -eu\n'
          if (primary !== urls[i]) downloadScript += 'if ! ' + command + this.shellQuote(primary) + '; then\n  ' + command + this.shellQuote(urls[i]) + '\nfi\n'
          else downloadScript += command + this.shellQuote(urls[i]) + '\n'
          await this.runComponentScript(downloadScript, 210000)
          await updateNotification(noticeId, { progress: 12 + (i + 1) * 22 })
        }
        await updateNotification(noticeId, { message: '下载完成，正在校验 SHA256…', progress: 82 })
        await this.runComponentScript('#!/bin/sh\nset -eu\ncd ' + this.shellQuote(dir) + '\nsha256sum -c SHA256SUMS\n', 90000)
        await updateNotification(noticeId, { message: 'SHA256 校验通过，正在核对设备信息…', progress: 86 })
        const details = JSON.parse(String(await fs.readFile(manifestPath) || '{}'))
        if (details.id !== 'hyperfile.video-player' || String(details.appId) !== '8026111800000010' || details.channel !== this.updateChannel || (release.commit && String(details.build && details.build.commit || '').toLowerCase() !== String(release.commit).toLowerCase())) throw new Error('组件身份、提交号或更新通道不匹配，已拒绝安装')
        if (!Array.isArray(details.platform) || details.platform.indexOf('youdao-x5') < 0 || !Array.isArray(details.architecture) || details.architecture.indexOf('armv7hf') < 0) throw new Error('组件不适用于当前设备')
        await updateNotification(noticeId, { message: '校验通过，正在调用系统安装器…', progress: 90 })
        this.componentStatus = '校验通过，正在调用系统安装器…'
        const native = await import('hyperfile_local_ops').then(m => m.default || m)
        const task = await native.installAmr(amrPath)
        const deadline = Date.now() + 300000
        while (Date.now() < deadline) {
          const result = await native.taskStatus(task.taskId)
          if (!result.running) {
            if (Number(result.exitCode) !== 0) throw new Error(String(result.output || '系统安装器执行失败'))
            this.componentInstalled = true
            if (release.commit) {
              const installedRecord = { id: 'hyperfile.video-player', channel: this.updateChannel, commit: String(release.commit).toLowerCase(), tag: release.tag_name, installedAt: new Date().toISOString() }
              await fs.writeFile('/userdisk/HyperFile_Data/components/installed.json', JSON.stringify(installedRecord))
              this.componentInstalledCommit = installedRecord.commit
              this.componentUpdateState = 'current'
            } else {
              this.componentUpdateState = 'unknown'
            }
            this.componentStatus = '组件安装完成'
            await completeNotification(noticeId, 'Video Player组件安装完成')
            this.showToast('视频播放器组件安装完成')
            return
          }
          await new Promise(resolve => setTimeout(resolve, 500))
        }
        throw new Error('系统安装任务超时')
      } catch (e) {
        this.componentError = '安装失败：' + (e && e.message ? e.message : e)
        if (noticeId) await completeNotification(noticeId, this.componentError, true)
        this.componentStatus = ''
      } finally { this.componentInstalling = false }
    },
    async uninstallSelectedComponent() {
      if (!this.componentInstalled || this.componentInstalling) return
      this.componentInstalling = true
      try {
        const native = await import('hyperfile_local_ops').then(m => m.default || m)
        const task = await native.uninstallApp('8026111800000010')
        const deadline = Date.now() + 180000
        while (Date.now() < deadline) {
          const result = await native.taskStatus(task.taskId)
          if (!result.running) {
            if (Number(result.exitCode) !== 0) throw new Error(String(result.output || '系统卸载器执行失败'))
            this.componentInstalled = false
            try { await fs.rm('/userdisk/HyperFile_Data/components/installed.json') } catch (e) {}
            this.componentStatus = 'Video Player已卸载'
            await this.refreshComponents()
            return
          }
          await new Promise(resolve => setTimeout(resolve, 500))
        }
        throw new Error('卸载任务超时')
      } catch (e) {
        this.componentError = '卸载失败：' + (e && e.message ? e.message : e)
      } finally { this.componentInstalling = false }
    },
    async StartManagedApp(app) {
      if (!app || !app.appid) return
      try {
        const native = await import('hyperfile_local_ops').then((m) => m.default || m)
        const task = await native.startApp(app.appid)
        this.showTaskResult(native, task.taskId, '启动应用：' + (app.name || app.appid))
      } catch (e) {
        this.showToast('启动应用失败：' + (e && e.message ? e.message : e))
      }
    },
    ConfirmUninstallApp(app) {
      if (!app || !app.appid) return
      this.selectedApp = app
      this.showAppUninstallConfirm = true
    },
    async UninstallManagedApp() {
      const app = this.selectedApp
      this.showAppUninstallConfirm = false
      if (!app || !app.appid) return
      try {
        const native = await import('hyperfile_local_ops').then((m) => m.default || m)
        const task = await native.uninstallApp(app.appid)
        await this.showTaskResult(native, task.taskId, '卸载应用：' + (app.name || app.appid))
        await this.refreshApps()
      } catch (e) {
        this.showToast('卸载应用失败：' + (e && e.message ? e.message : e))
      }
    },
    shellQuote(value) {
      return "'" + String(value).replace(/'/g, "'\\''") + "'"
    },
    async AddToShelf() {
      const entry = this.selectedEntry
      this.showFileActions = false
      if (!entry || this.paginationLoading) return
      this.paginationLoading = true
      try {
        await new Promise(resolve => this.$page.setTimeout(resolve, 16))
        await loadReaderSettings()
        const book = await addBook(entry.path, entry.name, getReaderSettings())
        this.showToast('已加入书架并保存原件：共 ' + book.pageCount + ' 页')
      } catch (e) {
        this.showToast('加入书架失败：' + (e && e.message ? e.message : e))
      } finally {
        this.paginationLoading = false
      }
    },
    async SetAsDesktopWallpaper() {
      const entry = this.selectedEntry
      this.showFileActions = false
      if (!entry || entry.isDirectory || !entry.path) return
      try {
        const ext = String(entry.extension || 'jpg').toLowerCase()
        const configDir = '/userdisk/HyperApps_Root/config/org.coratech.hyperfile'
        await fs.mkdir(configDir)
        const destination = configDir + '/desktop-wallpaper.' + ext
        if (await fs.exists(destination)) await fs.rm(destination)
        await copyPath(entry.path, destination)
        const oldExtensions = ['jpg', 'jpeg', 'png', 'webp', 'bmp', 'gif']
        for (let i = 0; i < oldExtensions.length; i++) {
          const candidate = configDir + '/desktop-wallpaper.' + oldExtensions[i]
          if (candidate === destination) continue
          if (await fs.exists(candidate)) {
            try { await fs.rm(candidate) } catch (e) {}
          }
        }
        await fs.writeFile(configDir + '/desktop.json', JSON.stringify({ wallpaper: destination }))
        this.showToast('已设为桌面壁纸')
      } catch (e) {
        this.showToast('设置壁纸失败：' + (e && e.message ? e.message : e))
      }
    },
    CopyToClipboard() {
      const entry = this.selectedEntry
      if (!entry) return
      this.clipboardPath = entry.path
      this.clipboardName = entry.name
      this.clipboardIsDirectory = !!entry.isDirectory
      this.showToast('已复制到剪贴板：' + entry.name)
    },
    async PasteFromClipboard() {
      const source = this.clipboardPath
      if (!source) return
      try {
        const sourceParentIndex = source.lastIndexOf('/')
        const sourceParent = normalizePath(sourceParentIndex <= 0 ? '/' : source.slice(0, sourceParentIndex))
        const destination = normalizePath(joinPath(this.currentPath, this.clipboardName))
        if (sourceParent === normalizePath(this.currentPath)) {
          this.showToast('源项目已经在当前文件夹')
          return
        }
        if (this.clipboardIsDirectory && (destination === source || destination.indexOf(source + '/') === 0)) {
          this.showToast('不能把文件夹复制到自身内部')
          return
        }
        if (await fs.exists(destination)) {
          this.showToast('目标位置已有同名项目')
          return
        }

        await copyPath(source, destination)
        this.showToast('已粘贴到当前目录')
        this.refreshLocal()
      } catch (e) {
        this.showToast('粘贴失败：' + (e && e.message ? e.message : e))
      }
    },
    async BeginMove() {
      if (!this.selectedEntry) return
      this.movingEntry = this.selectedEntry
      this.moveTargetPath = normalizePath(this.currentPath)
      this.showMovePicker = true
      await this.loadMoveDirectories()
    },
    async loadMoveDirectories() {
      const generation = ++this.moveLoadGeneration
      const targetPath = normalizePath(this.moveTargetPath)
      this.moveLoading = true
      this.moveError = ''
      try {
        const raw = await fs.readdir(targetPath, { withFileTypes: true })
        const directories = []
        for (let i = 0; i < (raw || []).length; i++) {
          if (generation !== this.moveLoadGeneration) return
          const item = raw[i]
          const name = item && item.name ? item.name : String(item || '')
          if (!name || name === '.' || name === '..') continue
          const path = normalizePath(item && item.path ? item.path : joinPath(targetPath, name))
          let directory = isDirectory(item)
          if (!directory) {
            try {
              const stat = await fs.stat(path)
              directory = !!(stat && (typeof stat.isDirectory === 'function'
                ? stat.isDirectory()
                : stat.isDirectory))
            } catch (e) {}
          }
          if (directory) directories.push({ name, path })
        }
        if (generation !== this.moveLoadGeneration) return
        directories.sort((a, b) => a.name.localeCompare(b.name))
        this.moveDirectories = directories
      } catch (e) {
        if (generation !== this.moveLoadGeneration) return
        this.moveDirectories = []
        this.moveError = '读取文件夹失败：' + (e && e.message ? e.message : e)
      } finally {
        if (generation === this.moveLoadGeneration) this.moveLoading = false
      }
    },
    async openMoveFolder(folder) {
      if (this.moveLoading || !folder || !folder.path) return
      this.moveTargetPath = normalizePath(folder.path)
      await this.loadMoveDirectories()
    },
    async moveTargetUp() {
      if (this.moveLoading || this.moveTargetPath === '/') return
      const index = this.moveTargetPath.lastIndexOf('/')
      this.moveTargetPath = index <= 0 ? '/' : this.moveTargetPath.slice(0, index)
      await this.loadMoveDirectories()
    },
    cancelMove() {
      this.moveLoadGeneration++
      this.showMovePicker = false
      this.moveDirectories = []
      this.moveLoading = false
      this.moveError = ''
      this.movingEntry = null
    },
    async ConfirmMove() {
      const entry = this.movingEntry
      if (!entry || this.moveLoading) return
      const source = normalizePath(entry.path)
      const target = normalizePath(this.moveTargetPath)
      const sourceParentIndex = source.lastIndexOf('/')
      const sourceParent = normalizePath(sourceParentIndex <= 0 ? '/' : source.slice(0, sourceParentIndex))
      if (target === sourceParent) {
        this.moveError = '项目已经位于此文件夹'
        return
      }
      if (entry.isDirectory && (target === source || target.indexOf(source + '/') === 0)) {
        this.moveError = '不能把文件夹移动到自身内部'
        return
      }
      const destination = normalizePath(joinPath(target, entry.name))
      try {
        if (await fs.exists(destination)) {
          this.moveError = '目标文件夹已有同名项目，请选择其他位置'
          return
        }
        await renamePath(source, destination)
        if (this.clipboardPath === source) {
          this.clipboardPath = ''
          this.clipboardName = ''
          this.clipboardIsDirectory = false
        }
        this.cancelMove()
        this.selectedEntry = null
        this.showFileActions = false
        await this.refreshLocal()
        this.showToast('已移动 ' + entry.name)
      } catch (e) {
        this.moveError = '移动失败：' + (e && e.message ? e.message : e)
      }
    },
    OpenRename() {
      const entry = this.selectedEntry
      if (!entry) return
      this.renameValue = entry.name
      this.showRename = true
    },
    CancelRename() {
      this.showRename = false
    },
    async ConfirmRename() {
      this.commitActiveTextInput()
      const entry = this.selectedEntry
      const name = String(this.renameValue || '').trim()
      this.CancelRename()
      if (!entry || !name || name.indexOf('/') >= 0) {
        this.showToast('文件名不合法')
        return
      }
      if (name === entry.name) return
      try {
        const dir = entry.path.slice(0, entry.path.lastIndexOf('/'))
        const destination = normalizePath(joinPath(dir || '/', name))
        if (await fs.exists(destination)) {
          this.showToast('目标位置已有同名项目')
          return
        }
        await renamePath(entry.path, destination)
        this.showToast('已重命名为 ' + name)
        this.refreshLocal()
      } catch (e) {
        this.showToast('重命名失败：' + (e && e.message ? e.message : e))
      }
    },
    OpenDelete() {
      this.showDelete = true
    },
    async ConfirmDelete() {
      const entry = this.selectedEntry
      this.showDelete = false
      if (!entry) return
      try {
        await fs.rm(entry.path)
        this.showToast('已删除 ' + entry.name)
        this.refreshLocal()
      } catch (e) {
        this.showToast('删除失败：' + (e && e.message ? e.message : e))
      }
    },
    selectOpenWith(type) {
      const entry = this.selectedEntry
      if (!entry || !entry.path) return
      this.showFileActions = false
      if (type === 'read') {
        this.openReader(entry)
      } else if (type === 'text-preview') {
        $falcon.navTo('file-text', {
          path: entry.path,
          name: entry.name,
          extension: entry.extension,
          size: entry.size
        })
      } else if (type === 'image') {
        $falcon.navTo('image-viewer', {
          path: entry.path,
          name: entry.name
        })
      } else if (type === 'video') {
        $falcon.navTo('video-player', {
          path: entry.path,
          name: entry.name
        })
      } else if (type === 'standalone-video') {
        // 独立播放器作为单独 MiniApp 安装；通过 Falcon 页面参数传递本地文件路径。
        $falcon.navTo('falcon://8026111800000010/video-player', {
          path: entry.path,
          name: entry.name
        })
      } else if (type === 'amr') {
        this.pendingInstallPath = entry.path
        this.pendingInstallInfo = null
        this.pendingInstallInfoError = ''
        this.installInfoLoading = true
        this.showInstallConfirm = true
        this.loadPendingAmrInfo(entry.path)
      } else if (type === 'shell') {
        this.pendingScriptPath = entry.path
        this.showScriptConfirm = true
      }
    },
    async loadPendingAmrInfo(path) {
      try {
        const native = await import('hyperfile_local_ops').then((m) => m.default || m)
        const info = await native.amrInfo(path)
        if (this.pendingInstallPath === path) this.pendingInstallInfo = info
      } catch (e) {
        if (this.pendingInstallPath === path) {
          this.pendingInstallInfoError = '读取应用信息失败：' + (e && e.message ? e.message : e)
        }
      } finally {
        if (this.pendingInstallPath === path) this.installInfoLoading = false
      }
    },
    async InstallLocalAmr() {
      if (this.installInfoLoading) return
      const path = this.pendingInstallPath
      this.showInstallConfirm = false
      if (!path) return
      try {
        const native = await import('hyperfile_local_ops').then((m) => m.default || m)
        if (this.isPendingSelfUpdate) {
          const task = await native.updateAmr(path)
          this.showToast('HyperFile 自更新已启动')
          this.showTaskResult(native, task.taskId, 'HyperFile 自更新')
          return
        }
        const task = await native.installAmr(path)
        this.showToast('安装任务已启动')
        this.showTaskResult(native, task.taskId, 'AMR 安装')
      } catch (e) {
        this.showToast('启动安装失败：' + (e && e.message ? e.message : e))
      }
    },
    async showTaskResult(native, taskId, title) {
      this.scriptResultTitle = title
      this.scriptResultText = '正在运行…'
      this.scriptRunning = true
      this.showScriptResult = true
      try {
        for (let i = 0; i < 600; i++) {
          const result = await native.taskStatus(taskId)
          this.scriptResultText = (result.output || '（无输出）') +
            (result.running ? '\n\n运行中…' : '\n\n退出码：' + result.exitCode)
          if (!result.running) {
            this.scriptRunning = false
            return
          }
          await new Promise((resolve) => this.$page.setTimeout(resolve, 500))
        }
        this.scriptRunning = false
        this.scriptResultText += '\n\n等待超时；任务可能仍在运行。'
      } catch (e) {
        this.scriptRunning = false
        this.scriptResultText = '读取任务结果失败：' + (e && e.message ? e.message : e)
      }
    },
    async RunShellScript() {
      const path = this.pendingScriptPath
      this.showScriptConfirm = false
      if (!path) return
      try {
        const native = await import('hyperfile_local_ops').then((m) => m.default || m)
        const task = await native.runScript(path)
        this.showTaskResult(native, task.taskId, path)
      } catch (e) {
        this.showToast('启动脚本失败：' + (e && e.message ? e.message : e))
      }
    },
    async refreshShare() {
      await this.RefreshStatus()
      await this.RefreshFiles()
      await this.RefreshDevices()
    },
    async RefreshDevices() {
      if (!this.running) {
        this.devices = []
        return
      }
      try {
        const http = await getHttp()
        this.devices = await http.devices()
      } catch (e) {
        this.devices = []
      }
      this.ScheduleDeviceRefresh()
    },
    ScheduleDeviceRefresh() {
      if (this.deviceRefreshScheduled || !this.running || this.page !== 'share') return
      this.deviceRefreshScheduled = true
      this.$page.setTimeout(() => {
        this.deviceRefreshScheduled = false
        if (this.page === 'share' && this.running) this.RefreshDevices()
      }, 3000)
    },
    OpenPeerPair(device) {
      this.peerPairName = device.name || 'HyperFile 设备'
      this.peerPairIp = device.ip
      this.peerPairPort = device.port || 8080
      this.peerCodeInput = ''
      this.showPeerPair = true
    },
    CancelPeerPair() {
      this.showPeerPair = false
      this.peerCodeInput = ''
    },
    async ConfirmPeerPair() {
      this.commitActiveTextInput()
      const code = String(this.peerCodeInput || '').trim()
      if (!code) { this.showToast('请输入访问验证码'); return }
      this.showPeerPair = false
      this.peerName = this.peerPairName
      this.peerIp = this.peerPairIp
      this.peerPort = this.peerPairPort
      this.peerCode = code
      this.peerCodeInput = ''
      this.peerConnected = true
      this.peerBrowseDir = ''
      this.peerEntries = []
      this.peerJobs = []
      await this.PeerBrowse()
    },
    DisconnectPeer() {
      this.peerConnected = false
      this.peerCode = ''
      this.peerEntries = []
      this.peerJobs = []
      this.peerBrowseDir = ''
      this.peerListingLoading = false
    },
    async PeerBrowse() {
      if (!this.peerConnected) return
      this.peerListingLoading = true
      this.peerEntries = []
      try {
        const http = await getHttp()
        await http.peerBrowse(this.peerIp, this.peerPort, this.peerCode, this.peerBrowseDir)
      } catch (e) {
        this.peerListingLoading = false
        this.showToast('发起浏览失败：' + (e && e.message ? e.message : e))
        return
      }
      this.SchedulePeerRefresh()
    },
    peerJoinPath(dir) {
      const base = String(this.peerBrowseDir || '').replace(/\/+$/, '')
      return base ? base + '/' + dir : dir
    },
    PeerEnterDir(entry) {
      if (!entry || !entry.directory) return
      this.peerBrowseDir = this.peerJoinPath(entry.name)
      this.PeerBrowse()
    },
    PeerUpDir() {
      const parts = String(this.peerBrowseDir || '').split('/').filter(Boolean)
      parts.pop()
      this.peerBrowseDir = parts.join('/')
      this.PeerBrowse()
    },
    async PeerFetch(entry) {
      if (!entry || entry.directory) return
      try {
        const http = await getHttp()
        const res = await http.peerFetch(this.peerIp, this.peerPort, this.peerCode, this.peerJoinPath(entry.name))
        if (res && res.ok) { this.showToast('开始接收：' + entry.name); this.SchedulePeerRefresh() }
        else this.showToast('接收失败：' + ((res && res.error) || '未知错误'))
      } catch (e) {
        this.showToast('接收失败：' + (e && e.message ? e.message : e))
      }
    },
    async PeerPush(name) {
      if (!name) return
      try {
        const http = await getHttp()
        const res = await http.peerPush(this.peerIp, this.peerPort, this.peerCode, name)
        if (res && res.ok) { this.showToast('开始发送：' + name); this.SchedulePeerRefresh() }
        else this.showToast('发送失败：' + ((res && res.error) || '未知错误'))
      } catch (e) {
        this.showToast('发送失败：' + (e && e.message ? e.message : e))
      }
    },
    async PeerCancelJob(job) {
      try {
        const http = await getHttp()
        await http.peerCancel(job.id)
      } catch (e) {
        this.showToast('取消失败：' + (e && e.message ? e.message : e))
      }
    },
    SchedulePeerRefresh() {
      if (this.peerRefreshScheduled || this.page !== 'share' || !this.peerConnected) return
      this.peerRefreshScheduled = true
      this.$page.setTimeout(() => {
        this.peerRefreshScheduled = false
        if (this.page === 'share' && this.peerConnected) this.PeerPoll()
      }, 1200)
    },
    async PeerPoll() {
      if (!this.peerConnected) return
      let stillActive = false
      try {
        const http = await getHttp()
        if (this.peerListingLoading) {
          const res = await http.peerListing()
          if (res && res.ok && res.listing) {
            this.peerEntries = (res.listing.entries || []).slice()
            this.peerListingLoading = false
          } else if (res && res.pending) {
            stillActive = true
          } else {
            this.peerListingLoading = false
            this.showToast('浏览失败：' + ((res && res.error) || '设备无响应'))
          }
        }
        const jobs = await http.peerJobs()
        this.peerJobs = (jobs && jobs.jobs) ? jobs.jobs.slice() : []
        if (this.peerJobs.some((job) => job.status === 'running' || job.status === 'queued')) stillActive = true
      } catch (e) {
        this.peerListingLoading = false
        return
      }
      if (stillActive) this.SchedulePeerRefresh()
    },
    peerVisibleJobs() {
      return this.peerJobs.slice(-8).reverse()
    },
    peerJobActive(job) {
      return job.status === 'running' || job.status === 'queued'
    },
    peerJobLabel(job) {
      const action = job.kind === 'download' ? '接收' : (job.kind === 'upload' ? '发送' : '浏览')
      const name = String(job.path || '').split('/').pop() || job.path || ''
      if (job.status === 'done') return action + '完成 · ' + name
      if (job.status === 'failed') return action + '失败 · ' + name
      if (job.status === 'canceled') return action + '已取消 · ' + name
      const total = Number(job.total) || 0
      const done = Number(job.done) || 0
      return total > 0 ? (action + '中 · ' + name + ' · ' + this.formatSize(done) + '/' + this.formatSize(total))
                       : (action + '中 · ' + name)
    },
    peerJobPercent(job) {
      const total = Number(job.total) || 0
      if (job.status === 'done') return 100
      if (total <= 0) return job.status === 'running' ? 12 : 0
      const pct = Math.round((Number(job.done) || 0) / total * 100)
      return Math.max(2, Math.min(100, pct))
    },
    async RefreshStatus() {
      try {
        const http = await getHttp()
        const st = await http.status()
        this.running = !!st.running
        this.initialized = !!st.initialized || this.running
        this.ip = st.ip || ''
        this.received = st.received || 0
        this.qrUrl = st.running && st.ip ? 'http://' + st.ip + ':' + st.port + '/' : ''
        this.updateToken = st.running ? String(await http.updateToken() || '').trim() : ''
        if (!st.running) this.devices = []
      } catch (e) {
        this.showToast('共享服务状态获取失败')
      }
    },
    async RefreshFiles() {
      try {
        await fs.mkdir(UPLOAD_DIR)
        const list = await fs.readdir(UPLOAD_DIR)
        this.files = (list || []).map((entry) => typeof entry === 'string' ? entry : entry.name).reverse()
      } catch (e) {
        this.files = []
      }
    },
    async waitForServer(attempts = 40) {
      const http = await getHttp()
      for (let i = 0; i < attempts; i++) {
        await new Promise((resolve) => this.$page.setTimeout(resolve, 200))
        const status = await http.status()
        if (status.running) return status
      }
      throw new Error('HTTP 服务启动超时，请检查 /userdisk/HyperFile/httpd.log')
    },
    async ConfirmSetup() {
      this.showSetupConfirm = false
      try {
        const http = await getHttp()
        const result = await http.initialize()
        if (result && result.initializing) {
          this.showToast('正在后台初始化 HTTP 服务…')
          let completed = false
          for (let i = 0; i < 120; i++) {
            await new Promise((resolve) => this.$page.setTimeout(resolve, 250))
            const state = await http.status()
            if (state.initialized) {
              completed = true
              break
            }
            if (state.initError) throw new Error(state.initError)
          }
          if (!completed) throw new Error('初始化超时，请检查 /userdisk/HyperFile/init.status 和 init.log')
        }
        this.initialized = true
        this.showToast('初始化完成，请再次启动共享服务')
      } catch (e) {
        this.showToast('初始化失败：' + (e && e.message ? e.message : e))
      }
    },
    async Toggle() {
      if (!this.running) {
        if (this.initialized) {
          this.StartHttpd()
        } else {
          this.showSetupConfirm = true
        }
        return
      }
      try {
        const http = await getHttp()
        const status = await http.stop()
        this.running = !!status.running
        this.qrUrl = ''
        this.updateToken = ''
        this.showToast('共享服务已停止')
      } catch (e) {
        this.showToast('停止服务失败：' + (e && e.message ? e.message : e))
      }
    },
    async StartHttpd() {
      try {
        const http = await getHttp()
        let status = await http.start(PORT, HTTP_ROOT)
        if (!status.running && status.starting) {
          this.showToast('正在启动共享服务…')
          status = await this.waitForServer()
        }
        this.running = !!status.running
        this.ip = status.ip || ''
        this.received = status.received || 0
        this.qrUrl = status.ip ? 'http://' + status.ip + ':' + status.port + '/' : ''
        this.updateToken = this.running ? String(await http.updateToken() || '').trim() : ''
        await this.RefreshDevices()
        this.showToast(this.running ? '共享服务已启动' : '启动失败')
      } catch (e) {
        this.showToast('启动失败：' + (e && e.message ? e.message : e))
        await this.RunDiagnostics()
      }
    },
    async EnableADB() {
      try {
        const http = await getHttp()
        await http.enableAdb()
        this.showToast('ADB 已开启')
      } catch (e) {
        this.showToast('开启 ADB 失败：' + (e && e.message ? e.message : e))
      }
    },
    async RunDiagnostics() {
      try {
        const http = await getHttp()
        const d = await http.diagnose()
        const yesNo = (value) => value === true ? '是' : (value === false ? '否' : '未知')
        this.diagnosticLines = [
          { label: '执行文件', value: d.path || '' },
          { label: '文件存在', value: yesNo(d.exists) },
          { label: '普通文件', value: yesNo(d.regularFile) },
          { label: '可执行', value: yesNo(d.executable) },
          { label: '权限', value: d.mode ? '0' + Number(d.mode).toString(8) : '未知' },
          { label: '文件大小', value: String(d.size || 0) + ' bytes' },
          { label: 'ELF 32 位', value: yesNo(d.elf32) },
          { label: 'ARM 架构', value: yesNo(d.arm) + ' (e_machine=' + String(d.elfMachine || 0) + ')' },
          { label: '检查错误', value: String(d.errno || 0) + ' / ' + (d.error || '') },
          { label: '挂载点', value: d.mountPoint || '未知' },
          { label: '挂载参数', value: d.mountOptions || '未知' },
          { label: 'noexec', value: d.noexec === 1 ? '是' : (d.noexec === 0 ? '否' : '无法读取') },
          { label: 'httpd.log', value: d.log || '空' }
        ]
        this.showDiagnostics = true
      } catch (e) {
        this.showToast('诊断失败：' + (e && e.message ? e.message : e))
      }
    },
    iconFor(entry) {
      return iconPathForName(entry && entry.name, !!(entry && entry.isDirectory))
    },
    iconForName(name) {
      return iconPathForName(name, false)
    }
  }
}
</script>

<style lang="less">
@import '../../styles/material.less';

.welcome-page { width:100%; height:100%; padding:0 54px; flex-direction:row; align-items:center; justify-content:center; background-color:#000000; border-radius:20px; }
.welcome-content { width:100%; height:100%; flex-direction:row; align-items:center; justify-content:center; }
.welcome-wordmark { width:581px; height:100%; flex-direction:row; align-items:center; flex-shrink:1; }
.welcome-word-hyper,.welcome-word-apps { font-family:"MiSans", "Mi Sans", sans-serif; font-size:50px; font-weight:400; }
.welcome-word-hyper { color:#FFFFFF; }
.welcome-word-apps { color:#2655ff; }
.welcome-next { width:100px; height:100px; margin-left:10px; flex-shrink:0; align-items:center; justify-content:center; border-radius:35px; background-color:#2655ff; }
.welcome-next-icon { width:50px; height:50px; object-fit:contain; }

.file-list-browser { width:100%; height:0; flex:1; min-height:0; flex-direction:column; padding:4px 12px 12px; }
.file-list-scroll { width:100%; height:0; flex:1; flex-direction:column; }
.file-list-row { width:100%; min-height:64px; padding:8px 12px; margin-bottom:1px; flex-direction:row; align-items:center; border-bottom:1px solid @outline-variant; }
.file-list-row-selected { background-color:@surface-container; border-radius:10px; }
.file-list-icon { width:36px; height:36px; margin-right:12px; object-fit:contain; flex-shrink:0; }
.file-list-copy { height:44px; flex:1; min-width:0; flex-direction:column; justify-content:center; }
.file-list-name { color:@on-surface; font-size:14px; lines:1; text-overflow:ellipsis; }
.file-list-meta { margin-top:4px; color:@on-surface-variant; font-size:11px; }
.file-list-chevron { width:16px; height:16px; margin-left:8px; opacity:0.55; flex-shrink:0; }

.local-browser-portrait { flex-direction:column; }
.local-shelf-portrait { width:100%; height:0; flex:1; padding:0 12px; flex-direction:row; flex-wrap:wrap; align-content:flex-start; }
.local-file-card-portrait { width:48%; height:144px; margin-right:2%; margin-bottom:12px; padding:12px; border-radius:16px; }
.local-card-cover-portrait { height:56px; border-radius:12px; }
.local-card-folder-portrait { height:56px; border-radius:12px; }
.local-card-name-viewport-portrait { margin-top:6px; }
.file-detail-panel-portrait { width:100%; height:260px; flex-shrink:0; margin-left:0; margin-top:8px; }
.about-body-portrait { flex-direction:column; }
.about-left-portrait { width:100%; height:152px; flex-shrink:0; padding-left:8px; }
.about-right-panel-portrait { width:100%; height:0; flex:1; padding:8px; }

.share-shelf-portrait { flex-direction:column; padding:8px 12px 20px; }
.settings-shelf-portrait { flex-direction:column; padding:8px 12px 20px; }
 .share-feature-card-portrait { width:100%; height:248px; margin-right:0; margin-bottom:12px; flex-shrink:0; }
 .share-directory-card-portrait { width:100%; height:220px; margin-right:0; margin-bottom:12px; flex-shrink:0; }
.share-info-card-portrait { width:100%; height:184px; margin-right:0; margin-bottom:12px; flex-shrink:0; }
.settings-card-portrait { width:100%; margin-right:0; margin-bottom:12px; flex-shrink:0; }
.settings-card-actions-portrait { width:100%; height:190px; }
.settings-card-about-portrait { width:100%; height:88px; }
.apps-shelf-portrait { flex-direction:row; flex-wrap:wrap; align-content:flex-start; padding:10px 12px; }
.app-card-portrait { width:30%; height:132px; margin-right:3.3%; margin-bottom:12px; padding:12px; }

.app-store-body { flex-direction:column; }
.app-store-toolbar { min-height:52px; padding:6px 16px; flex-direction:row; align-items:center; justify-content:space-between; background-color:@surface-container-low; }
.app-store-toolbar-copy { flex:1; flex-direction:column; }
.app-store-toolbar-title { color:@on-surface; font-size:14px; font-weight:bold; }
.app-store-toolbar-hint { margin-top:2px; color:@on-surface-variant; font-size:10px; }
.app-store-channel-switch { flex-direction:row; align-items:center; }
.app-store-channel-option { min-width:58px; height:30px; margin-left:6px; padding:0 10px; align-items:center; justify-content:center; border-radius:15px; background-color:@surface-container; }
.app-store-channel-option text { color:@on-surface-variant; font-size:11px; }
.app-store-channel-option-active { background-color:@primary-container; }
.app-store-channel-option-active text { color:@on-primary-container; font-weight:bold; }

.share-devices-card { width:300px; height:100%; margin-right:14px; padding:18px; border-radius:18px; background-color:@surface-container; flex-shrink:0; }
.share-devices-card-portrait { width:100%; height:auto; margin-right:0; margin-bottom:12px; flex-shrink:0; }
.device-peer-row { padding:12px 0; border-bottom:1px solid @outline-variant; flex-direction:row; align-items:center; }
.device-peer-info { flex:1; flex-direction:column; }
.device-peer-name { color:@on-surface; font-size:14px; font-weight:bold; }
.device-peer-address { margin-top:4px; color:@on-surface-variant; font-size:12px; }
.device-peer-action { min-width:64px; height:36px; margin-left:8px; padding:0 16px; align-items:center; justify-content:center; border-radius:18px; background-color:@primary-container; }
.device-peer-action-label { color:@on-primary-container; font-size:13px; font-weight:bold; }
.share-peer-card { width:340px; height:100%; margin-right:14px; padding:18px; border-radius:18px; background-color:@surface-container; flex-shrink:0; }
.share-peer-card-portrait { width:100%; height:auto; margin-right:0; margin-bottom:12px; flex-shrink:0; }
.peer-card-head { flex-direction:row; align-items:center; justify-content:space-between; margin-bottom:8px; }
.peer-card-title-wrap { flex:1; flex-direction:column; }
.peer-card-actions { flex-direction:row; align-items:center; }
.peer-mini-button { min-width:56px; height:34px; margin-left:6px; padding:0 14px; align-items:center; justify-content:center; border-radius:17px; background-color:@surface-container-low; }
.peer-mini-button-ghost { background-color:@surface; }
.peer-mini-button-primary { background-color:@primary-container; }
.peer-mini-label { color:@on-surface-variant; font-size:13px; }
.peer-mini-label-primary { color:@on-primary-container; font-weight:bold; }
.peer-file-row { padding:12px 0; border-bottom:1px solid @outline-variant; flex-direction:row; align-items:center; }
.peer-file-info { flex:1; flex-direction:column; }
.peer-file-name { color:@on-surface; font-size:14px; }
.peer-file-meta { margin-top:3px; color:@on-surface-variant; font-size:12px; }
.peer-section-label { margin-top:14px; margin-bottom:2px; color:@primary; font-size:13px; font-weight:bold; }
.peer-job-row { margin-top:10px; flex-direction:column; }
.peer-job-top { flex-direction:row; align-items:center; justify-content:space-between; }
.peer-job-label { flex:1; color:@on-surface-variant; font-size:13px; }
.peer-job-cancel { margin-left:8px; padding:6px 0; color:@primary; font-size:13px; font-weight:bold; }
.peer-progress-track { margin-top:5px; height:8px; border-radius:4px; background-color:@surface-container-low; overflow:hidden; }
.peer-progress-fill { height:8px; border-radius:4px; background-color:@primary-container; }
.component-manager-body { flex-direction:column; }

.component-settings-body,.app-update-body { flex:1; padding:12px 18px; flex-direction:column; }
.component-settings-header,.app-update-header { height:48px; flex-direction:row; align-items:center; }
.component-settings-title,.app-update-title { margin-left:12px; color:@on-surface; font-size:17px; font-weight:bold; }
.component-settings-card,.app-update-card { padding:16px; background-color:@surface-container; border-radius:12px; }
.app-update-scroll { flex:1; }
.app-update-state { margin:8px 0 12px; color:@primary; font-size:13px; font-weight:bold; }
.component-settings-value { margin:12px 0; padding:10px; background-color:@surface; border-radius:8px; color:@on-surface; font-size:12px; }
.about-channel-label { margin-top:12px; color:@on-surface-variant; font-size:11px; }
.about-channel-switch { margin-top:6px; flex-direction:row; }
.about-channel-option { min-width:62px; height:30px; margin-right:6px; padding:0 10px; align-items:center; justify-content:center; border-radius:15px; background-color:@surface-container; }
.about-channel-option text { color:@on-surface-variant; font-size:11px; }
.about-channel-option-active { background-color:@primary-container; }
.about-channel-option-active text { color:@on-primary-container; font-weight:bold; }
.about-update-status { margin-top:8px; color:@primary; font-size:12px; }
.component-manager-toolbar { min-height:48px; padding:6px 16px; flex-direction:row; align-items:center; justify-content:space-between; background-color:@surface-container-low; }
.component-manager-toolbar-copy { flex:1; flex-direction:column; }
.component-manager-toolbar-title { color:@on-surface; font-size:14px; font-weight:bold; }
.component-manager-toolbar-hint { margin-top:2px; color:@on-surface-variant; font-size:10px; }
.component-manager-source { max-width:300px; height:34px; padding:0 10px; flex-direction:row; align-items:center; background-color:@surface-container; border-radius:8px; }
.component-manager-source-label { margin-right:8px; color:@on-surface-variant; font-size:11px; }
.component-manager-source-value { color:@on-surface; font-size:11px; }
</style>

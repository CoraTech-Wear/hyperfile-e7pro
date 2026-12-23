/*
 * http_server.c — HyperFile 最小 HTTP 文件接收服务器（纯 C，无 quickjs 依赖）
 *
 * 功能面（刻意最小）：
 *   GET  /            -> 内置上传网页（web_upload_html）
 *   GET  /apps        -> 内置应用管理网页
 *   GET  /api/download?path= -> 受限流式下载共享目录中的普通文件
 *   GET  /api/apps    -> 只读已安装应用注册表并返回可卸载标记
 *   GET  /status      -> JSON 状态
 *   GET  /api/package-info?path= -> 读取 AMR manifest 元数据
 *   PUT|POST /upload  -> 流式接收 body 写入 upload 目录；文件名取
 *                        query ?name= 或 X-File-Name 头（URL 解码 + basename 消毒）
 *   其他              -> 404
 *
 * 并发模型：单 server 线程串行处理连接（手机单人传文件场景够用，免锁）。
 * 停止：hf_server_stop() 置停止位并 close 监听 fd，accept 报错退出后 join。
 *
 * 本文件可脱离 quickjs 独立编译测试（见 test_main.c / tools/build-http-plugin.sh --test）。
 *
 * SPDX-License-Identifier: AGPL-3.0
 */

#include "http_server.h"
#include "file_manager.h"
#include "amr_info.h"
#include "amr_update.h"
#include "app_manager.h"
#include "web_shell.h"
#include "hf_ascii.h"

#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <ifaddrs.h>
#include <limits.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <sys/types.h>
#include <time.h>
#include <unistd.h>
#include <strings.h>
#include <sys/wait.h>

#define HF_MAX_DOWNLOAD_BYTES (512LL * 1024LL * 1024LL)

static const char AUTH_HTML[] =
"<!doctype html><html lang=\"zh-CN\"><meta charset=\"utf-8\"><meta name=\"viewport\" content=\"width=device-width,initial-scale=1\"><title>HyperFile 登录</title>"
"<style>*{box-sizing:border-box}body{margin:0;min-height:100vh;background:#f7f5fb;color:#1c1b1f;font:16px system-ui;display:grid;place-items:center;padding:20px}.card{width:min(420px,100%);background:#fffbff;border:1px solid #e7e0ec;border-radius:28px;padding:30px}h1{font-size:24px;margin:0 0 8px;color:#6750a4}.muted{color:#625f67;font-size:14px;line-height:1.5}input,button{width:100%;padding:15px;border-radius:14px;font:inherit;margin-top:16px}input{border:1px solid #79747e;background:#fff}button{border:0;background:#6750a4;color:#fff;font-weight:600;cursor:pointer}#msg{color:#b3261e;font-size:14px;margin-top:12px}</style>"
"<body><main class=\"card\"><h1>HyperFile</h1><p class=\"muted\">输入词典笔连接信息中显示的访问验证码。</p><form id=\"login\"><input id=\"code\" type=\"password\" inputmode=\"numeric\" autocomplete=\"current-password\" maxlength=\"16\" placeholder=\"访问验证码\" required><button>登录</button></form><div id=\"msg\"></div></main>"
"<script>document.getElementById('login').onsubmit=function(e){e.preventDefault();var code=document.getElementById('code').value,msg=document.getElementById('msg');msg.textContent='验证中…';fetch('/api/auth/login',{method:'POST',headers:{'X-HyperFile-Code':code}}).then(function(r){return r.json().then(function(j){if(!r.ok)throw Error(j.error||'登录失败');return j})}).then(function(){location.replace('/')}).catch(function(x){msg.textContent=x.message;document.getElementById('code').value=''})};</script></body></html>";

/* ---------------- 内置上传网页（单文件，无外部依赖） ---------------- */

static const char WEB_UPLOAD_HTML[] =
"<!DOCTYPE html>\n"
"<html lang=\"zh-CN\"><head><meta charset=\"utf-8\">"
"<meta name=\"viewport\" content=\"width=device-width,initial-scale=1\">"
"<title>HyperFile</title><style>"
":root{color-scheme:light;font-family:Roboto,system-ui,sans-serif;background:#f7f5fb;color:#1c1b1f}"
"*{box-sizing:border-box}body{margin:0;min-height:100vh;background:#f7f5fb}header{height:72px;padding:0 28px;display:flex;align-items:center;justify-content:space-between;background:#fffbff;border-bottom:1px solid #e7e0ec}"
"h1{font-size:22px;margin:0;color:#6750a4;font-weight:650}.hint{font-size:13px;color:#79747e}"
"header nav{display:flex;gap:8px}header nav a{padding:10px 14px;border-radius:999px;color:#49454f;text-decoration:none;font-size:14px}header nav a:hover{background:#eee8f5}"
"main{max-width:1120px;margin:28px auto;padding:0 20px}.toolbar{display:flex;flex-wrap:wrap;gap:10px;margin:18px 0}"
"button,.pick{border:0;border-radius:999px;padding:11px 18px;background:#e9e1f2;color:#4a4458;font-size:14px;cursor:pointer;display:inline-flex;align-items:center;justify-content:center}"
"button.primary,.pick{background:#6750a4;color:#fff;font-weight:600}button.danger{background:#f9dedc;color:#8c1d18}button:hover,.pick:hover{filter:brightness(.97)}"
".crumb{padding:14px 18px;background:#fff;border:1px solid #e7e0ec;border-radius:16px;color:#625f67;overflow-wrap:anywhere}"
".panel{margin-top:14px;background:#fff;border:1px solid #e7e0ec;border-radius:20px;overflow:hidden;box-shadow:0 2px 8px #211a2a08}"
".entry{display:grid;grid-template-columns:minmax(0,1fr) 100px 160px;gap:12px;align-items:center;padding:14px 18px;border-bottom:1px solid #f0ebf5}"
".entry:last-child{border-bottom:0}.name{overflow:hidden;text-overflow:ellipsis;white-space:nowrap;cursor:pointer;color:#29252f}"
".folder{color:#6750a4;font-weight:600}.meta{font-size:12px;color:#79747e;text-align:right}.actions{display:flex;justify-content:flex-end;gap:6px}.actions button{padding:8px 12px;font-size:12px}"
"input[type=file]{display:none}.empty{padding:36px;text-align:center;color:#79747e}.status{min-height:24px;color:#625f67;font-size:13px;margin:12px 2px}"
".upload-progress{display:none;margin:0 2px 14px;padding:16px 18px;background:#fff;border:1px solid #e7e0ec;border-radius:18px}.upload-progress.active{display:block}.upload-progress-head{display:flex;justify-content:space-between;gap:12px;font-size:13px;color:#49454f;margin-bottom:10px}.upload-progress-track{height:8px;background:#e7e0ec;border-radius:99px;overflow:hidden}.upload-progress-fill{height:100%;width:0;background:#6750a4;border-radius:99px;transition:width .08s linear}.upload-progress-detail{font-size:12px;color:#79747e;margin-top:8px}"
"@media(max-width:620px){header{padding:0 14px}main{padding:0 10px}.entry{grid-template-columns:minmax(0,1fr) 64px}.meta{display:none}.actions{grid-column:1/-1;justify-content:flex-start}}"
"</style></head><body><header><h1>HyperFile</h1><nav><a href=\"/\">文件管理</a><a href=\"/apps\">应用管理</a><a href=\"/terminal\">Shell</a><a href=\"/about\">关于</a></nav></header>"
"<main><div class=\"crumb\" id=\"crumb\">/</div><div class=\"toolbar\">"
"<label class=\"pick\">上传文件<input id=\"upload\" type=\"file\" multiple></label>"
"<button class=\"primary\" id=\"newdir\">新建文件夹</button><button id=\"paste\">粘贴</button>"
"<button id=\"up\">上一级</button><button id=\"refresh\">刷新</button></div><div class=\"status\" id=\"status\"></div>"
"<div class=\"upload-progress\" id=\"uploadProgress\"><div class=\"upload-progress-head\"><span id=\"uploadProgressName\">上传中</span><span id=\"uploadProgressPercent\">0%</span></div><div class=\"upload-progress-track\"><div class=\"upload-progress-fill\" id=\"uploadProgressFill\"></div></div><div class=\"upload-progress-detail\" id=\"uploadProgressDetail\">准备上传…</div></div>"
"<section class=\"panel\" id=\"list\"></section></main><script>"
"var current='Favorite/HyperFile',clipboard=null;var list=document.getElementById('list'),statusEl=document.getElementById('status');"
"function enc(v){return encodeURIComponent(v)}function join(a,b){return a?a+'/'+b:b}"
"function say(s){statusEl.textContent=s}function api(url,method){return fetch(url,{method:method||'GET'}).then(function(r){return r.json().then(function(j){if(!r.ok||j.ok===false)throw Error(j.error||('HTTP '+r.status));return j})})}"
"function installAmr(rel,name){function start(selfUpdate){var url='/api/install?path='+enc(rel)+(selfUpdate?'&selfUpdate=1':'');"
"return api(url,'POST').then(function(result){say(result.updating?'HyperFile 自更新已启动，更新完成后会自动重新启动':'安装命令已启动，日志：/userdisk/HyperFile/install.log')})}"
"api('/api/package-info?path='+enc(rel)).then(function(data){var m=data.manifest||{},selfUpdate=m.appid==='8026111800000002';"
"var lines=[selfUpdate?'确认启动 HyperFile 自更新？':'确认安装以下 AMR 应用包？','应用名称：'+(m.appName||name||'未提供'),'App ID：'+(m.appid||'未提供'),'版本：'+(m.version||'未提供')];"
"if(m.description)lines.push('简介：'+m.description);if(selfUpdate)lines.push('将由独立更新器替换 HyperFile 并在完成后重新启动。');"
"if(confirm(lines.join('\\n')))return start(selfUpdate);say('已取消安装')},function(e){"
"if(confirm('读取应用信息失败：'+e.message+'\\n仍要继续安装吗？'))return start(false);say('已取消安装')}).catch(function(e){say('启动安装失败：'+e.message)})}"
"function load(){document.getElementById('crumb').textContent='/'+current;list.innerHTML='';"
"api('/api/files?path='+enc(current)).then(function(data){var entries=data.entries||[];entries.sort(function(a,b){return (b.directory-a.directory)||a.name.localeCompare(b.name)});"
"if(!entries.length){list.innerHTML='<div class=empty>此文件夹为空</div>';return}"
"entries.forEach(function(e){var rel=join(current,e.name),row=document.createElement('div');row.className='entry';"
"var name=document.createElement('div');name.className='name'+(e.directory?' folder':'');name.textContent=(e.directory?'▸ ':'')+e.name;"
"name.onclick=function(){if(e.directory){current=rel;load()}};row.appendChild(name);"
"var meta=document.createElement('div');meta.className='meta';meta.textContent=e.directory?'文件夹':formatSize(e.size);row.appendChild(meta);"
"var actions=document.createElement('div');actions.className='actions';"
"if(!e.directory){var down=document.createElement('button');down.textContent='下载';down.onclick=function(){location.href='/api/download?path='+enc(rel)};actions.appendChild(down)}"
"var cp=document.createElement('button');cp.textContent='复制';cp.onclick=function(){clipboard=rel;say('已复制：'+rel)};actions.appendChild(cp);"
"if(!e.directory && /\\.amr$/i.test(e.name)){var ins=document.createElement('button');ins.className='primary';ins.textContent='安装';ins.onclick=function(){installAmr(rel,e.name)};actions.appendChild(ins)}"
"var del=document.createElement('button');del.className='danger';del.textContent='删除';del.onclick=function(){if(!confirm('确定删除 '+e.name+'？'))return;api('/api/file?path='+enc(rel),'DELETE').then(function(){say('已删除');load()}).catch(function(x){say('删除失败：'+x.message)})};actions.appendChild(del);"
"row.appendChild(actions);list.appendChild(row)});}).catch(function(e){say('读取失败：'+e.message)})}"
"function formatSize(n){if(n<1024)return n+' B';if(n<1048576)return (n/1024).toFixed(1)+' KB';return (n/1048576).toFixed(1)+' MB'}"
"document.getElementById('refresh').onclick=load;"
"document.getElementById('up').onclick=function(){if(!current)return;current=current.split('/').slice(0,-1).join('/');load()};"
"document.getElementById('newdir').onclick=function(){var n=prompt('文件夹名称');if(!n)return;api('/api/mkdir?path='+enc(join(current,n)),'POST').then(function(){say('文件夹已创建');load()}).catch(function(e){say('创建失败：'+e.message)})};"
"document.getElementById('paste').onclick=function(){if(!clipboard){say('剪贴板为空');return}var name=clipboard.split('/').pop(),dest=join(current,name);"
"api('/api/copy?src='+enc(clipboard)+'&dest='+enc(dest),'POST').then(function(){say('已粘贴：'+dest);load()}).catch(function(e){say('粘贴失败：'+e.message)})};"
"var progressBox=document.getElementById('uploadProgress'),progressName=document.getElementById('uploadProgressName'),progressPercent=document.getElementById('uploadProgressPercent'),progressFill=document.getElementById('uploadProgressFill'),progressDetail=document.getElementById('uploadProgressDetail');"
"function setUploadProgress(file,index,total,percent,loaded,size){progressBox.className='upload-progress active';progressName.textContent=file;progressPercent.textContent=Math.round(percent)+'%';progressFill.style.width=Math.max(0,Math.min(100,percent))+'%';progressDetail.textContent='文件 '+index+'/'+total+' · '+formatSize(loaded)+' / '+formatSize(size)}"
"document.getElementById('upload').onchange=function(){var files=Array.prototype.slice.call(this.files);var i=0;function next(){if(i>=files.length){say('上传完成');progressPercent.textContent='100%';progressFill.style.width='100%';progressDetail.textContent='全部 '+files.length+' 个文件已上传';load();return}var file=files[i++],xhr=new XMLHttpRequest();say('正在上传：'+file.name);setUploadProgress(file.name,i,files.length,0,0,file.size);"
"xhr.open('PUT','/upload?path='+enc(current)+'&name='+enc(file.name));xhr.upload.onprogress=function(e){if(e.lengthComputable)setUploadProgress(file.name,i,files.length,e.total?e.loaded/e.total*100:0,e.loaded,e.total)};xhr.onload=function(){if(xhr.status===200){setUploadProgress(file.name,i,files.length,100,file.size,file.size);next()}else{say('上传失败：'+file.name);progressDetail.textContent='上传失败，已停止队列'}};xhr.onerror=function(){say('网络错误：'+file.name);progressDetail.textContent='网络错误，已停止队列'};xhr.send(file)}if(files.length){progressBox.className='upload-progress active';next()}this.value=''};"
"load();</script></body></html>\n";

static const char APPS_HTML[] =
"<!DOCTYPE html><html lang=\"zh-CN\"><head><meta charset=\"utf-8\">"
"<meta name=\"viewport\" content=\"width=device-width,initial-scale=1\"><title>应用管理 - HyperFile</title><style>"
":root{color-scheme:light;font-family:Roboto,system-ui,sans-serif;background:#f7f5fb;color:#1c1b1f}"
"*{box-sizing:border-box}body{margin:0;min-height:100vh;background:#f7f5fb}header{height:72px;padding:0 28px;display:flex;align-items:center;justify-content:space-between;background:#fffbff;border-bottom:1px solid #e7e0ec}"
"h1{font-size:22px;margin:0;color:#6750a4;font-weight:650}nav{display:flex;gap:8px}nav a{padding:10px 14px;border-radius:999px;color:#49454f;text-decoration:none;font-size:14px}nav a:hover{background:#eee8f5}"
"main{max-width:980px;margin:28px auto;padding:0 20px}.toolbar{display:flex;flex-wrap:wrap;gap:10px;margin:18px 0}button,.pick{border:0;border-radius:999px;padding:11px 18px;background:#e9e1f2;color:#4a4458;font-size:14px;cursor:pointer;display:inline-flex;align-items:center;justify-content:center}button.primary,.pick{background:#6750a4;color:#fff;font-weight:600}button.danger{background:#f9dedc;color:#8c1d18}button:disabled{opacity:.55;cursor:default}input[type=file]{display:none}"
".panel{margin-top:14px;background:#fff;border:1px solid #e7e0ec;border-radius:20px;overflow:hidden}.app{display:grid;grid-template-columns:minmax(0,1fr) 150px;gap:12px;align-items:center;padding:16px 18px;border-bottom:1px solid #f0ebf5}.app:last-child{border-bottom:0}.name{font-weight:600;overflow-wrap:anywhere}.meta{font-size:12px;color:#79747e;margin-top:4px;overflow-wrap:anywhere}.actions{display:flex;justify-content:flex-end;gap:6px}.actions button{padding:8px 12px;font-size:12px}.empty{padding:36px;text-align:center;color:#79747e}.status{min-height:24px;color:#625f67;font-size:13px;margin:12px 2px;white-space:pre-wrap}"
"@media(max-width:620px){header{padding:0 14px}main{padding:0 10px}.app{grid-template-columns:minmax(0,1fr)}.actions{justify-content:flex-start}}"
"</style></head><body><header><h1>HyperFile</h1><nav><a href=\"/\">文件管理</a><a href=\"/apps\">应用管理</a><a href=\"/terminal\">Shell</a><a href=\"/about\">关于</a></nav></header>"
"<main><h2>设备应用</h2><p>可启动已安装应用；仅支持卸载的应用会显示卸载操作。安装 AMR 后由 miniapp_cli 安装。</p>"
"<div class=\"toolbar\"><label class=\"pick\">选择 AMR 安装<input id=\"amr\" type=\"file\" accept=\".amr,application/octet-stream\"></label><button id=\"refresh\">刷新</button></div>"
"<div class=\"status\" id=\"status\"></div><section class=\"panel\" id=\"apps\"></section></main><script>"
"var statusEl=document.getElementById('status'),container=document.getElementById('apps');"
"function say(text){statusEl.textContent=text}function request(url,method){return fetch(url,{method:method||'GET'}).then(function(r){return r.json().then(function(j){if(!r.ok||j.ok===false)throw Error(j.error||('HTTP '+r.status));return j})})}"
"function beginInstall(name){var path='Favorite/HyperFile/'+name;request('/api/package-info?path='+encodeURIComponent(path)).then(function(data){var m=data.manifest||{},lines=['确认安装以下 AMR 应用包？','应用名称：'+(m.appName||name),'App ID：'+(m.appid||'未知'),'版本：'+(m.version||'未知')];if(m.description)lines.push('简介：'+m.description);"
"if(!confirm(lines.join('\\n'))){say('已取消安装；AMR 文件保留在共享目录');return}return request('/api/install?path='+encodeURIComponent(path),'POST').then(function(result){say(result.updating?'HyperFile 更新已启动':'AMR 安装命令已启动，请稍后刷新')})}).catch(function(e){say('读取或安装 AMR 失败：'+e.message)})}"
"function load(){container.innerHTML='<div class=empty>正在读取应用列表…</div>';request('/api/apps').then(function(data){container.innerHTML='';var apps=data.apps||[];"
"if(!apps.length){container.innerHTML='<div class=empty>没有读取到已安装应用</div>';return}apps.forEach(function(app){var row=document.createElement('div');row.className='app';var info=document.createElement('div'),name=document.createElement('div'),meta=document.createElement('div');"
"name.className='name';name.textContent=app.name||app.appid;meta.className='meta';meta.textContent='版本 '+(app.version||'未知')+' · App ID '+app.appid;info.appendChild(name);info.appendChild(meta);row.appendChild(info);"
"var actions=document.createElement('div');actions.className='actions';var start=document.createElement('button');start.className='primary';start.textContent='启动';start.onclick=function(){start.disabled=true;request('/api/apps/start?appid='+encodeURIComponent(app.appid),'POST').then(function(){say('已发送启动命令：'+app.name)}).catch(function(e){say('启动失败：'+e.message)}).then(function(){start.disabled=false})};actions.appendChild(start);"
"if(app.uninstallAllowed){var remove=document.createElement('button');remove.className='danger';remove.textContent='卸载';remove.onclick=function(){if(!confirm('确认卸载 '+(app.name||app.appid)+'？'))return;remove.disabled=true;request('/api/apps/uninstall?appid='+encodeURIComponent(app.appid),'POST').then(function(){say('卸载命令已发送，请稍后刷新')}).catch(function(e){say('卸载失败：'+e.message);remove.disabled=false})};actions.appendChild(remove)}row.appendChild(actions);container.appendChild(row)})"
"}).catch(function(e){container.innerHTML='<div class=empty></div>';say('读取应用列表失败：'+e.message)})}"
"document.getElementById('refresh').onclick=load;document.getElementById('amr').onchange=function(){var file=this.files&&this.files[0];this.value='';if(!file)return;if(!/\\.amr$/i.test(file.name)){say('请选择 .amr 应用包');return}say('正在上传 AMR 包 '+file.name+'…');"
"var name='hyperfile-install-'+Date.now()+'-'+Math.random().toString(36).slice(2)+'.amr',xhr=new XMLHttpRequest();xhr.open('PUT','/upload?path=Favorite%2FHyperFile&name='+encodeURIComponent(name));xhr.onload=function(){if(xhr.status!==200){say('AMR 上传失败：HTTP '+xhr.status);return}say('AMR 已上传，正在读取应用信息…');beginInstall(name)};xhr.onerror=function(){say('AMR 上传网络错误')};xhr.send(file)};load();</script></body></html>\n";


static const char ABOUT_HTML[] =
"<!DOCTYPE html><html lang=\"zh-CN\"><head><meta charset=\"utf-8\">"
"<meta name=\"viewport\" content=\"width=device-width,initial-scale=1\">"
"<title>关于 HyperFile</title><style>"
"body{margin:0;background:#f7f5fb;color:#1c1b1f;font:15px system-ui,sans-serif}"
"header{padding:18px 24px;background:#fffbff;border-bottom:1px solid #e7e0ec;display:flex;justify-content:space-between}"
"a{color:#6750a4;text-decoration:none;margin-left:14px}main{max-width:720px;margin:30px auto;padding:0 18px}"
".card{background:#fffbff;border:1px solid #e7e0ec;border-radius:24px;padding:24px;margin-top:18px}"
"input,button{padding:12px;border-radius:12px;border:1px solid #79747e;background:#fff;color:#1c1b1f;margin:8px 0}"
"button{background:#6750a4;color:#fff;border:0;font-weight:600;cursor:pointer}"
".muted{color:#625f67;font-size:13px;line-height:1.6}#status{margin-top:12px;color:#6750a4}"
"</style></head><body><header><b>HyperFile</b><nav><a href=\"/\">文件管理</a><a href=\"/apps\">应用管理</a><a href=\"/about\">关于</a></nav></header>"
"<main><h2>关于 HyperFile</h2><p class=\"muted\">HyperFile 文件传输与设备管理工具。</p>"
"<section class=\"card\"><h3>手动更新</h3>"
"<p class=\"muted\">选择 HyperFile AMR 更新包。服务端校验文件大小、AMR 格式及 HyperFile App ID；更新期间服务会停止，完成后应用自动重新启动。</p>"
"<input id=\"pkg\" type=\"file\" accept=\".amr\"><br>"

"<button id=\"update\">手动更新</button><div id=\"status\"></div></section>"
"<script>var btn=document.getElementById('update'),statusEl=document.getElementById('status');"
"function request(url,method,headers,body){return fetch(url,{method:method,headers:headers,body:body}).then(function(r){return r.json().then(function(j){if(!r.ok||!j.ok)throw Error(j.error||('HTTP '+r.status));return j})})}"
"function cancelUpdate(){return request('/api/update/preview','DELETE',{},null)}"
"function showUpdating(){document.body.innerHTML='<main style=\"font:16px sans-serif;text-align:center;padding:40px\"><h2>HyperFile 正在更新</h2><p>更新程序已启动。请勿关闭设备或中断电源，完成后 HyperFile 将自动重新启动。</p><p>如长时间未恢复，请查看 /tmp/hyperfile-update.log。</p></main>'}"
"btn.onclick=function(){var f=document.getElementById('pkg').files[0];"
"if(!f){statusEl.textContent='请先选择 AMR 文件';return}"
"btn.disabled=true;statusEl.textContent='正在上传并读取应用信息…';var headers={'X-File-Name':f.name};"
"request('/api/update','PUT',headers,f).then(function(data){var m=data.manifest||{};"
"var lines=['应用名称：'+(m.appName||'未提供'),'App ID：'+(m.appid||'未提供'),'版本：'+(m.version||'未提供')];if(m.description)lines.push('简介：'+m.description);"
"if(m.appid!=='8026111800000002')return cancelUpdate().then(function(){throw Error('所选 AMR 不是 HyperFile（App ID 不匹配）')});"
"if(!confirm(lines.join('\\n')+'\\n\\n确认卸载并安装此 HyperFile 版本？'))return cancelUpdate(token).then(function(){return {cancelled:true}});"
"return request('/api/update/confirm','POST',{},null).then(function(){return {started:true}})}).then(function(result){"
"if(result&&result.started)showUpdating();else{btn.disabled=false;statusEl.textContent='已取消更新'}}).catch(function(e){btn.disabled=false;statusEl.textContent='更新失败：'+e.message})};"
"</script></main></body></html>";

/* ---------------- 全局状态（单 server 线程 + 主线程读，够用） ---------------- */

static hf_status_t g_status;
static int g_listen_fd = -1;
static volatile int g_stop = 0;
static pthread_t g_thread;
static int g_thread_started = 0;
static pthread_mutex_t g_lock = PTHREAD_MUTEX_INITIALIZER;
static char g_auth_session[65];
static time_t g_auth_expiry;
typedef struct { char ip[64]; int failures; time_t window_start; time_t locked_until; } hf_auth_attempt_t;
static hf_auth_attempt_t g_auth_attempts[16];
static unsigned g_auth_attempt_cursor;


/* ---------------- 工具 ---------------- */

/* 取非回环 IPv4，wlan0 优先 */
static void hf_detect_ip(char* out, size_t outlen)
{
    out[0] = '\0';
    struct ifaddrs* ifap = NULL;
    if (getifaddrs(&ifap) != 0)
        return;

    char fallback[64] = "";
    for (struct ifaddrs* p = ifap; p; p = p->ifa_next) {
        if (!p->ifa_addr || p->ifa_addr->sa_family != AF_INET)
            continue;
        struct sockaddr_in* sin = (struct sockaddr_in*)p->ifa_addr;
        char buf[64];
        if (!inet_ntop(AF_INET, &sin->sin_addr, buf, sizeof(buf)))
            continue;
        if (strcmp(buf, "127.0.0.1") == 0)
            continue;
        if (p->ifa_name && (strstr(p->ifa_name, "wlan") || strstr(p->ifa_name, "eth") ||
                            strstr(p->ifa_name, "en"))) {
            snprintf(out, outlen, "%s", buf);
            break;
        }
        if (!fallback[0])
            snprintf(fallback, sizeof(fallback), "%s", buf);
    }
    freeifaddrs(ifap);
    if (!out[0])
        snprintf(out, outlen, "%s", fallback);
}

/* URL 解码（%XX 与 + -> 空格），就地写 out，返回 out */
static char* hf_url_decode(char* out, size_t outlen, const char* in)
{
    size_t o = 0;
    for (size_t i = 0; in[i] && o + 1 < outlen; i++) {
        if (in[i] == '%' && in[i + 1] && in[i + 2]) {
            char hex[3] = { in[i + 1], in[i + 2], 0 };
            out[o++] = (char)strtol(hex, NULL, 16);
            i += 2;
        } else if (in[i] == '+') {
            out[o++] = ' ';
        } else {
            out[o++] = in[i];
        }
    }
    out[o] = '\0';
    return out;
}

/* 文件名消毒：URL 解码 -> basename -> 去控制字符/穿越；空则按时间戳命名 */
static void hf_sanitize_name(char* out, size_t outlen, const char* raw)
{
    char decoded[512];
    hf_url_decode(decoded, sizeof(decoded), raw ? raw : "");

    const char* base = decoded;
    for (const char* p = decoded; *p; p++) {
        if (*p == '/' || *p == '\\')
            base = p + 1;
    }

    size_t o = 0;
    for (size_t i = 0; base[i] && o + 1 < outlen; i++) {
        unsigned char c = (unsigned char)base[i];
        if (c < 0x20 || c == 0x7f)
            continue;
        out[o++] = (char)c;
    }
    out[o] = '\0';

    /* 纯点名（"." ".."）视为非法 */
    int all_dots = out[0] != '\0';
    for (size_t i = 0; out[i]; i++) {
        if (out[i] != '.') {
            all_dots = 0;
            break;
        }
    }
    if (all_dots)
        out[0] = '\0';

    if (!out[0])
        snprintf(out, outlen, "upload-%ld", (long)time(NULL));
}

/* ---------------- HTTP 读写小工具 ---------------- */

/* 读到 \r\n\r\n；返回头长度（含空行），出错 -1，超上限 -2 */
static int hf_read_headers(int fd, char* buf, size_t buflen, size_t* total_read)
{
    size_t used = 0;
    while (used + 1 < buflen) {
        ssize_t n = recv(fd, buf + used, buflen - 1 - used, 0);
        if (n <= 0)
            return -1;
        used += (size_t)n;
        buf[used] = '\0';
        const char* end = strstr(buf, "\r\n\r\n");
        if (end) {
            if (total_read) *total_read = used;
            return (int)(end - buf) + 4; /* header length including terminator */
        }
    }
    return -2;
}

static void hf_send_all(int fd, const char* data, size_t len)
{
    size_t sent = 0;
    while (sent < len) {
        ssize_t n = send(fd, data + sent, len - sent, 0);
        if (n <= 0)
            return;
        sent += (size_t)n;
    }
}

static void hf_respond(int fd, int code, const char* reason, const char* ctype,
                       const char* body, size_t bodylen)
{
    char head[256];
    int hlen = snprintf(head, sizeof(head),
                        "HTTP/1.1 %d %s\r\n"
                        "Content-Type: %s\r\n"
                        "Content-Length: %zu\r\n"
                        "Connection: close\r\n"
                        "Access-Control-Allow-Origin: *\r\n"
                        "\r\n",
                        code, reason, ctype, bodylen);
    hf_send_all(fd, head, (size_t)hlen);
    if (bodylen)
        hf_send_all(fd, body, bodylen);
}

static void hf_respond_json(int fd, int code, const char* json)
{
    hf_respond(fd, code, code == 200 ? "OK" : "Error", "application/json",
               json, strlen(json));
}

static void hf_respond_manifest(int fd, const char *manifest, size_t length)
{
    static const char prefix[] = "{\"ok\":true,\"manifest\":";
    size_t prefix_length = sizeof(prefix) - 1;
    char *response;
    if (length > HF_AMR_MANIFEST_MAX) {
        hf_respond_json(fd, 400, "{\"ok\":false,\"error\":\"AMR manifest is too large\"}");
        return;
    }
    response = malloc(prefix_length + length + 2);
    if (!response) {
        hf_respond_json(fd, 500, "{\"ok\":false,\"error\":\"cannot allocate manifest response\"}");
        return;
    }
    memcpy(response, prefix, prefix_length);
    memcpy(response + prefix_length, manifest, length);
    response[prefix_length + length] = '}';
    response[prefix_length + length + 1] = '\0';
    hf_respond_json(fd, 200, response);
    free(response);
}

/* 从头部里取一个字段值（大小写不敏感），找到返回 1 */
static int hf_get_header(const char* headers, const char* name, char* out, size_t outlen)
{
    size_t namelen = strlen(name);
    for (const char* p = headers; *p;) {
        const char* eol = strstr(p, "\r\n");
        size_t linelen = eol ? (size_t)(eol - p) : strlen(p);
        if (linelen > namelen && strncasecmp(p, name, namelen) == 0 && p[namelen] == ':') {
            const char* v = p + namelen + 1;
            while (*v == ' ' || *v == '\t')
                v++;
            size_t vlen = linelen - (size_t)(v - p);
            if (vlen >= outlen)
                vlen = outlen - 1;
            memcpy(out, v, vlen);
            out[vlen] = '\0';
            /* 去尾部空白 */
            while (vlen && (out[vlen - 1] == ' ' || out[vlen - 1] == '\t' ||
                            out[vlen - 1] == '\r'))
                out[--vlen] = '\0';
            return 1;
        }
        p = eol ? eol + 2 : p + linelen;
    }
    return 0;
}

/* 从请求路径里取 query 参数值 */
static int hf_get_query(const char* path, const char* name, char* out, size_t outlen)
{
    const char* q = strchr(path, '?');
    if (!q)
        return 0;
    q++;
    size_t namelen = strlen(name);
    while (*q) {
        if (strncmp(q, name, namelen) == 0 && q[namelen] == '=') {
            const char* v = q + namelen + 1;
            size_t vlen = 0;
            while (v[vlen] && v[vlen] != '&')
                vlen++;
            if (vlen >= outlen)
                vlen = outlen - 1;
            memcpy(out, v, vlen);
            out[vlen] = '\0';
            return 1;
        }
        while (*q && *q != '&')
            q++;
        if (*q == '&')
            q++;
    }
    return 0;
}

static int hf_get_query_decoded(const char *path, const char *name,
                                char *out, size_t outlen)
{
    const char *query = strchr(path, '?');
    size_t name_length = strlen(name);
    if (!query)
        return 0;
    for (query++; *query;) {
        const char *value;
        size_t used = 0;
        if (strncmp(query, name, name_length) == 0 && query[name_length] == '=') {
            value = query + name_length + 1;
            while (*value && *value != '&') {
                unsigned char decoded = (unsigned char)*value++;
                if (decoded == '%') {
                    int high, low;
                    if (!value[0] || !value[1] ||
                        !hf_is_xdigit((unsigned char)value[0]) ||
                        !hf_is_xdigit((unsigned char)value[1]))
                        return -1;
                    high = hf_is_digit((unsigned char)value[0]) ? value[0] - '0' :
                           hf_to_lower((unsigned char)value[0]) - 'a' + 10;
                    low = hf_is_digit((unsigned char)value[1]) ? value[1] - '0' :
                          hf_to_lower((unsigned char)value[1]) - 'a' + 10;
                    decoded = (unsigned char)(high * 16 + low);
                    value += 2;
                }
                if (!decoded || decoded < 0x20 || decoded == 0x7f || used + 1 >= outlen)
                    return -1;
                out[used++] = (char)decoded;
            }
            out[used] = '\0';
            return 1;
        }
        while (*query && *query != '&')
            query++;
        if (*query == '&')
            query++;
    }
    return 0;
}

static int hf_send_file_all(int fd, const char *data, size_t length)
{
    size_t sent = 0;
    while (sent < length) {
        ssize_t amount = send(fd, data + sent, length - sent, MSG_NOSIGNAL);
        if (amount < 0 && errno == EINTR)
            continue;
        if (amount <= 0)
            return -1;
        sent += (size_t)amount;
    }
    return 0;
}

static void hf_handle_download(int fd, const char *path)
{
    char relative[512] = "", filename[256], encoded[768];
    struct stat info;
    const char *base;
    int file_fd, header_length;
    size_t used = 0;
    char header[1280], buffer[16384];
    if (hf_get_query_decoded(path, "path", relative, sizeof(relative)) != 1) {
        hf_respond_json(fd, 400, "{\"ok\":false,\"error\":\"invalid download path\"}");
        return;
    }
    file_fd = hf_fm_open_regular(g_status.dir, relative, &info);
    if (file_fd < 0) {
        hf_respond_json(fd, 400, "{\"ok\":false,\"error\":\"file not found or path is invalid\"}");
        return;
    }
    if (info.st_size < 0 || info.st_size > HF_MAX_DOWNLOAD_BYTES) {
        close(file_fd);
        hf_respond_json(fd, 413, "{\"ok\":false,\"error\":\"file exceeds 512 MiB download limit\"}");
        return;
    }
    base = strrchr(relative, '/');
    base = base ? base + 1 : relative;
    snprintf(filename, sizeof(filename), "%s", base);
    for (const unsigned char *p = (const unsigned char *)filename; *p; p++) {
        int safe = (*p >= 'A' && *p <= 'Z') || (*p >= 'a' && *p <= 'z') ||
                   (*p >= '0' && *p <= '9') || strchr("!#$&+-.^_`|~", *p) != NULL;
        if (safe) {
            if (used + 1 >= sizeof(encoded)) break;
            encoded[used++] = (char)*p;
        } else {
            if (used + 3 >= sizeof(encoded)) break;
            snprintf(encoded + used, sizeof(encoded) - used, "%%%02X", *p);
            used += 3;
        }
    }
    encoded[used] = '\0';
    header_length = snprintf(header, sizeof(header),
        "HTTP/1.1 200 OK\r\nContent-Type: application/octet-stream\r\n"
        "Content-Length: %lld\r\nContent-Disposition: attachment; filename=\"download\"; "
        "filename*=UTF-8''%s\r\nCache-Control: no-store\r\n"
        "X-Content-Type-Options: nosniff\r\nConnection: close\r\n\r\n",
        (long long)info.st_size, encoded);
    if (header_length < 0 || (size_t)header_length >= sizeof(header) ||
        hf_send_file_all(fd, header, (size_t)header_length) != 0) {
        close(file_fd);
        return;
    }
    while (info.st_size > 0) {
        size_t wanted = info.st_size > (off_t)sizeof(buffer)
            ? sizeof(buffer) : (size_t)info.st_size;
        ssize_t amount = read(file_fd, buffer, wanted);
        if (amount < 0 && errno == EINTR)
            continue;
        if (amount <= 0 || hf_send_file_all(fd, buffer, (size_t)amount) != 0)
            break;
        info.st_size -= amount;
    }
    close(file_fd);
}

static void hf_handle_apps(int fd)
{
    char json[128 * 1024];
    if (hf_apps_list_json(json, sizeof(json)) != 0) {
        hf_respond_json(fd, 500, "{\"ok\":false,\"error\":\"cannot read installed app registry\"}");
        return;
    }
    hf_respond_json(fd, 200, json);
}

static void hf_handle_app_action(int fd, const char *path, int action)
{
    char appid[65] = "";
    int query_result = hf_get_query_decoded(path, "appid", appid, sizeof(appid));
    if (query_result != 1 || !hf_app_id_valid(appid)) {
        hf_respond_json(fd, 400, "{\"ok\":false,\"error\":\"invalid app ID\"}");
        return;
    }
    if (hf_app_spawn(action, appid) != 0) {
        int saved = errno;
        if (saved == EPERM) {
            hf_respond_json(fd, 403, "{\"ok\":false,\"error\":\"app does not allow uninstall\"}");
        } else {
            char response[192];
            snprintf(response, sizeof(response),
                     "{\"ok\":false,\"error\":\"cannot start miniapp_cli action (errno %d)\"}",
                     saved);
            hf_respond_json(fd, saved == EINVAL ? 400 : (saved == ENOENT ? 404 : 500), response);
        }
        return;
    }
    hf_respond_json(fd, 200, "{\"ok\":true,\"started\":true}");
}

/* Launch miniapp_cli without a shell; the HTTP request never waits for installation. */
static int hf_launch_amr_install(const char *filepath)
{
    int pipefd[2];
    pid_t first;
    if (pipe(pipefd) != 0) return -1;
    (void)fcntl(pipefd[1], F_SETFD, FD_CLOEXEC);
    first = fork();
    if (first < 0) { close(pipefd[0]); close(pipefd[1]); return -1; }
    if (first == 0) {
        pid_t second;
        close(pipefd[0]);
        if (setsid() < 0) _exit(126);
        second = fork();
        if (second < 0) _exit(126);
        if (second > 0) _exit(0);
        int logfd = open("/userdisk/HyperFile/install.log", O_WRONLY | O_CREAT | O_APPEND, 0644);
        if (logfd >= 0) {
            (void)dup2(logfd, STDOUT_FILENO);
            (void)dup2(logfd, STDERR_FILENO);
            if (logfd > STDERR_FILENO) close(logfd);
        }
        char *const argv[] = { (char *)"miniapp_cli", (char *)"install", (char *)filepath, NULL };
        execvp("miniapp_cli", argv);
        int saved = errno;
        (void)write(pipefd[1], &saved, sizeof(saved));
        _exit(127);
    }
    close(pipefd[1]);
    int status = 0;
    while (waitpid(first, &status, 0) < 0 && errno == EINTR) {}
    int child_errno = 0;
    ssize_t n;
    do { n = read(pipefd[0], &child_errno, sizeof(child_errno)); } while (n < 0 && errno == EINTR);
    close(pipefd[0]);
    if (n > 0) { errno = child_errno; return -1; }
    if (n < 0) return -1;
    return 0; /* CLOEXEC closed the pipe: exec succeeded. */
}

#define UPDATE_PACKAGE "/tmp/hyperfile-update.amr"
#define UPDATE_PART "/tmp/hyperfile-update.amr.part"
#define UPDATE_TOKEN_FILE "/tmp/hyperfile-update.token"

static int hf_write_all(int fd, const char *data, size_t length)
{
    size_t offset = 0;
    while (offset < length) {
        ssize_t n = write(fd, data + offset, length - offset);
        if (n < 0 && errno == EINTR) continue;
        if (n <= 0) return -1;
        offset += (size_t)n;
    }
    return 0;
}

static void hf_handle_update(int fd, const char *headers, const char *body_prefix,
                             size_t prefix_len, long content_len)
{
    char filename[256] = "";
    int out = -1;
    long remain;
    int failed = 0;
    if (access("/tmp/hyperfile-update.lock", F_OK) == 0) {
        hf_respond_json(fd, 409, "{\"ok\":false,\"error\":\"an update is already running\"}");
        return;
    }
    if (!hf_get_header(headers, "X-File-Name", filename, sizeof(filename)) ||
        strlen(filename) < 4 || strcasecmp(filename + strlen(filename) - 4, ".amr") != 0 ||
        content_len < 1024 || content_len > 256L * 1024L * 1024L) {
        hf_respond_json(fd, 400, "{\"ok\":false,\"error\":\"select a valid AMR package (1 KB to 256 MB)\"}");
        return;
    }
    (void)unlink(UPDATE_PART);
    out = open(UPDATE_PART, O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC, 0600);
    if (out < 0) {
        hf_respond_json(fd, 500, "{\"ok\":false,\"error\":\"cannot create update staging file\"}");
        return;
    }
    remain = content_len;
    if (prefix_len) {
        size_t n = prefix_len < (size_t)remain ? prefix_len : (size_t)remain;
        if (hf_write_all(out, body_prefix, n) != 0) failed = 1;
        else remain -= (long)n;
    }
    char buffer[16384];
    while (!failed && remain > 0) {
        size_t want = remain > (long)sizeof(buffer) ? sizeof(buffer) : (size_t)remain;
        ssize_t n = recv(fd, buffer, want, 0);
        if (n <= 0) { failed = 1; break; }
        if (hf_write_all(out, buffer, (size_t)n) != 0) { failed = 1; break; }
        remain -= n;
    }
    if (remain != 0) failed = 1;
    if (!failed && fsync(out) != 0) failed = 1;
    if (close(out) != 0) failed = 1;
    out = -1;
    if (failed) {
        unlink(UPDATE_PART);
        hf_respond_json(fd, 500, "{\"ok\":false,\"error\":\"update upload was incomplete\"}");
        return;
    }
    if (rename(UPDATE_PART, UPDATE_PACKAGE) != 0) {
        unlink(UPDATE_PART);
        hf_respond_json(fd, 500, "{\"ok\":false,\"error\":\"cannot finalize update package\"}");
        return;
    }
    char *manifest = NULL;
    size_t manifest_length = 0;
    if (hf_amr_read_manifest(UPDATE_PACKAGE, &manifest, &manifest_length) != 0) {
        char msg[192];
        snprintf(msg, sizeof(msg), "{\"ok\":false,\"error\":\"cannot read AMR manifest (errno %d)\"}", errno);
        unlink(UPDATE_PACKAGE);
        hf_respond_json(fd, 400, msg);
        return;
    }
    if (!hf_amr_manifest_appid_matches(manifest, manifest_length, HF_HYPERFILE_APP_ID)) {
        free(manifest); unlink(UPDATE_PACKAGE);
        hf_respond_json(fd, 400, "{\"ok\":false,\"error\":\"AMR App ID does not match HyperFile\"}");
        return;
    }
    hf_respond_manifest(fd, manifest, manifest_length);
    free(manifest);
}

static void hf_handle_update_confirm(int fd, const char *headers)
{
    (void)headers;
    if (access("/tmp/hyperfile-update.lock", F_OK) == 0) {
        hf_respond_json(fd, 409, "{\"ok\":false,\"error\":\"an update is already running\"}");
        return;
    }
    if (hf_amr_start_staged_update() != 0) {
        char msg[192];
        int status = errno == EBUSY ? 409 : 400;
        snprintf(msg, sizeof(msg), "{\"ok\":false,\"error\":\"cannot start staged HyperFile update (errno %d)\"}", errno);
        hf_respond_json(fd, status, msg);
        return;
    }
    hf_respond_json(fd, 200, "{\"ok\":true,\"started\":true}");
}

static void hf_handle_update_cancel(int fd, const char *headers)
{
    (void)headers;
    if (access("/tmp/hyperfile-update.lock", F_OK) == 0) {
        hf_respond_json(fd, 409, "{\"ok\":false,\"error\":\"an update is already running\"}");
        return;
    }
    if ((unlink(UPDATE_PACKAGE) != 0 && errno != ENOENT) ||
        (unlink(UPDATE_PART) != 0 && errno != ENOENT)) {
        hf_respond_json(fd, 500, "{\"ok\":false,\"error\":\"cannot remove staged update package\"}");
        return;
    }
    hf_respond_json(fd, 200, "{\"ok\":true,\"cancelled\":true}");
}


static hf_auth_attempt_t *hf_auth_attempt_for(const char *ip)
{
    for(size_t i=0;i<16;i++)if(g_auth_attempts[i].ip[0]&&strcmp(g_auth_attempts[i].ip,ip)==0)return &g_auth_attempts[i];
    hf_auth_attempt_t *a=&g_auth_attempts[g_auth_attempt_cursor++%16];memset(a,0,sizeof(*a));snprintf(a->ip,sizeof(a->ip),"%s",ip);return a;
}
static int hf_auth_cookie_valid(const char *headers)
{
    char cookie[512]="",value[80]="";if(!hf_get_header(headers,"Cookie",cookie,sizeof(cookie)))return 0;
    char *p=strstr(cookie,"HFSESSION=");if(!p)return 0;p+=10;size_t n=0;while(p[n]&&p[n]!=';'&&n<sizeof(value)-1)n++;memcpy(value,p,n);value[n]=0;
    if(!g_auth_session[0]||time(NULL)>g_auth_expiry||strlen(value)!=64)return 0;
    unsigned char diff=0;for(size_t i=0;i<64;i++)diff|=(unsigned char)(value[i]^g_auth_session[i]);return diff==0;
}
static void hf_auth_login(int fd,const char *headers,const char *ip)
{
    time_t now=time(NULL);hf_auth_attempt_t *a=hf_auth_attempt_for(ip);
    if(a->locked_until>now){hf_respond_json(fd,429,"{\"ok\":false,\"error\":\"登录失败过多，暂时锁定\"}");return;}
    char supplied[64]="";hf_get_header(headers,"X-HyperFile-Code",supplied,sizeof(supplied));supplied[strcspn(supplied,"\r\n")]=0;
    FILE *fp=fopen(UPDATE_TOKEN_FILE,"r");char expected[64]="";if(fp){fgets(expected,sizeof(expected),fp);fclose(fp);}expected[strcspn(expected,"\r\n")]=0;
    size_t n=strlen(expected),m=strlen(supplied);unsigned char diff=(unsigned char)(n^m);for(size_t i=0;i<n;i++)diff|=(unsigned char)(expected[i]^(i<m?supplied[i]:0));
    if(!expected[0]||diff){if(!a->window_start||now-a->window_start>60){a->window_start=now;a->failures=0;}if(++a->failures>=5){a->locked_until=now+60;a->failures=0;}
      hf_respond_json(fd,a->locked_until>now?429:401,a->locked_until>now?"{\"ok\":false,\"error\":\"已锁定 60 秒\"}":"{\"ok\":false,\"error\":\"访问验证码错误\"}");return;}
    a->failures=0;a->window_start=0;a->locked_until=0;
    unsigned char random[32];int rnd=open("/dev/urandom",O_RDONLY);if(rnd>=0){(void)read(rnd,random,sizeof(random));close(rnd);}else memset(random,(unsigned char)(now^getpid()),sizeof(random));
    static const char hex[]="0123456789abcdef";for(size_t i=0;i<32;i++){g_auth_session[i*2]=hex[random[i]>>4];g_auth_session[i*2+1]=hex[random[i]&15];}g_auth_session[64]=0;g_auth_expiry=now+28800;
    const char body[]="{\"ok\":true}";char response[512];int len=snprintf(response,sizeof(response),"HTTP/1.1 200 OK\r\nContent-Type: application/json\r\nContent-Length: %zu\r\nSet-Cookie: HFSESSION=%s; Path=/; HttpOnly; SameSite=Strict; Max-Age=28800\r\nCache-Control: no-store\r\nConnection: close\r\n\r\n%s",strlen(body),g_auth_session,body);hf_send_all(fd,response,(size_t)len);
}

/* ---------------- 连接处理 ---------------- */

static void hf_handle_upload(int fd, const char* path, const char* headers,
                             const char* body_prefix, size_t prefix_len, long content_len)
{
    if (content_len < 0) {
        hf_respond_json(fd, 411, "{\"ok\":false,\"error\":\"need Content-Length\"}");
        return;
    }

    char raw_name[512] = "";
    if (!hf_get_query(path, "name", raw_name, sizeof(raw_name)))
        hf_get_header(headers, "X-File-Name", raw_name, sizeof(raw_name));

    char name[512];
    char relative_dir[512] = "";
    char upload_dir[PATH_MAX];
    hf_sanitize_name(name, sizeof(name), raw_name);
    if (hf_get_query(path, "path", relative_dir, sizeof(relative_dir))) {
        char decoded_dir[512];
        hf_url_decode(decoded_dir, sizeof(decoded_dir), relative_dir);
        snprintf(relative_dir, sizeof(relative_dir), "%s", decoded_dir);
    }
    if (hf_fm_resolve_dir(g_status.dir, relative_dir, upload_dir, sizeof(upload_dir)) != 0) {
        hf_respond_json(fd, 400, "{\"ok\":false,\"error\":\"invalid upload directory\"}");
        return;
    }

    char filepath[PATH_MAX];
    if (snprintf(filepath, sizeof(filepath), "%s/%s", upload_dir, name) >= (int)sizeof(filepath)) {
        hf_respond_json(fd, 400, "{\"ok\":false,\"error\":\"file path too long\"}");
        return;
    }

    FILE* fp = fopen(filepath, "wb");
    if (!fp) {
        hf_respond_json(fd, 500, "{\"ok\":false,\"error\":\"open file failed\"}");
        return;
    }

    /* 先写已读到的前缀，再把剩下的 body 收完 */
    long remain = content_len;
    if (prefix_len) {
        size_t w = prefix_len < (size_t)remain ? prefix_len : (size_t)remain;
        fwrite(body_prefix, 1, w, fp);
        remain -= (long)w;
    }
    char buf[16384];
    while (remain > 0) {
        size_t want = remain > (long)sizeof(buf) ? sizeof(buf) : (size_t)remain;
        ssize_t n = recv(fd, buf, want, 0);
        if (n <= 0)
            break;
        fwrite(buf, 1, (size_t)n, fp);
        remain -= n;
    }
    fclose(fp);

    if (remain > 0) {
        /* 没收完，当失败，删残文件 */
        unlink(filepath);
        hf_respond_json(fd, 500, "{\"ok\":false,\"error\":\"transfer interrupted\"}");
        return;
    }

    pthread_mutex_lock(&g_lock);
    g_status.received += 1;
    snprintf(g_status.last_file, sizeof(g_status.last_file), "%.255s", name);
    pthread_mutex_unlock(&g_lock);

    char json[640];
    snprintf(json, sizeof(json), "{\"ok\":true,\"name\":\"%s\",\"size\":%ld}", name, content_len);
    hf_respond_json(fd, 200, json);
}

static void hf_handle_conn(int fd, const char *client_ip)
{
    char headers[16384];
    size_t total_read = 0;
    int hlen = hf_read_headers(fd, headers, sizeof(headers), &total_read);
    if (hlen <= 0) {
        close(fd);
        return;
    }

    /* 请求行：METHOD SP PATH SP HTTP/x.x */
    char method[16] = "", path[1024] = "";
    sscanf(headers, "%15s %1023s", method, path);

    if(strcmp(method,"POST")==0&&strcmp(path,"/api/auth/login")==0){hf_auth_login(fd,headers,client_ip);close(fd);return;}
    if(!hf_auth_cookie_valid(headers)){if(strcmp(method,"GET")==0&&strcmp(path,"/")==0)hf_respond(fd,200,"OK","text/html; charset=utf-8",AUTH_HTML,sizeof(AUTH_HTML)-1);else hf_respond_json(fd,401,"{\"ok\":false,\"error\":\"需要登录\"}");close(fd);return;}
    /* body 可能已经随头部一起读进来了，记下前缀 */
    const char* body_prefix = headers + hlen;
    /* Use the byte count returned by recv; strlen is invalid for binary bodies. */
    size_t prefix_len = total_read > (size_t)hlen ? total_read - (size_t)hlen : 0;

    char cl_buf[32] = "";
    long content_len = -1;
    if (hf_get_header(headers, "Content-Length", cl_buf, sizeof(cl_buf)))
        content_len = strtol(cl_buf, NULL, 10);

    if (strcmp(method, "GET") == 0 && strcmp(path, "/terminal") == 0) {
        hf_shell_serve_page(fd);
    } else if (strcmp(method, "GET") == 0 && strcmp(path, "/api/shell") == 0) {
        if (hf_shell_upgrade(fd, headers))
            return; /* detached WebSocket worker owns fd */
    } else if (strcmp(method, "GET") == 0 && strcmp(path, "/") == 0) {
        hf_respond(fd, 200, "OK", "text/html; charset=utf-8",
                   WEB_UPLOAD_HTML, sizeof(WEB_UPLOAD_HTML) - 1);
    } else if (strcmp(method, "GET") == 0 && strcmp(path, "/apps") == 0) {
        hf_respond(fd, 200, "OK", "text/html; charset=utf-8",
                   APPS_HTML, sizeof(APPS_HTML) - 1);
    } else if (strcmp(method, "GET") == 0 && strcmp(path, "/about") == 0) {
        hf_respond(fd, 200, "OK", "text/html; charset=utf-8", ABOUT_HTML, sizeof(ABOUT_HTML) - 1);
    } else if (strcmp(method, "GET") == 0 && strncmp(path, "/api/download?", 14) == 0) {
        hf_handle_download(fd, path);
    } else if (strcmp(method, "GET") == 0 && strcmp(path, "/api/apps") == 0) {
        hf_handle_apps(fd);
    } else if (strcmp(method, "POST") == 0 && strncmp(path, "/api/apps/start?", 16) == 0) {
        hf_handle_app_action(fd, path, HF_APP_START);
    } else if (strcmp(method, "POST") == 0 && strncmp(path, "/api/apps/uninstall?", 20) == 0) {
        hf_handle_app_action(fd, path, HF_APP_UNINSTALL);
    } else if (strcmp(method, "GET") == 0 && strncmp(path, "/api/files", 10) == 0) {
        char rel[512] = "", decoded[512], json[32768];
        hf_get_query(path, "path", rel, sizeof(rel));
        hf_url_decode(decoded, sizeof(decoded), rel);
        if (hf_fm_list(g_status.dir, decoded, json, sizeof(json)) == 0)
            hf_respond_json(fd, 200, json);
        else
            hf_respond_json(fd, 400, "{\"ok\":false,\"error\":\"cannot list directory\"}");
    } else if (strcmp(method, "POST") == 0 && strncmp(path, "/api/mkdir", 10) == 0) {
        char rel[512] = "", decoded[512];
        hf_get_query(path, "path", rel, sizeof(rel));
        hf_url_decode(decoded, sizeof(decoded), rel);
        if (hf_fm_mkdir(g_status.dir, decoded) == 0)
            hf_respond_json(fd, 200, "{\"ok\":true}");
        else
            hf_respond_json(fd, 400, "{\"ok\":false,\"error\":\"cannot create directory\"}");
    } else if (strcmp(method, "DELETE") == 0 && strncmp(path, "/api/file", 9) == 0) {
        char rel[512] = "", decoded[512];
        hf_get_query(path, "path", rel, sizeof(rel));
        hf_url_decode(decoded, sizeof(decoded), rel);
        if (hf_fm_delete(g_status.dir, decoded) == 0)
            hf_respond_json(fd, 200, "{\"ok\":true}");
        else
            hf_respond_json(fd, 400, "{\"ok\":false,\"error\":\"cannot delete item\"}");
    } else if (strcmp(method, "POST") == 0 && strncmp(path, "/api/copy", 9) == 0) {
        char src[512] = "", dst[512] = "", decoded_src[512], decoded_dst[512];
        hf_get_query(path, "src", src, sizeof(src));
        hf_get_query(path, "dest", dst, sizeof(dst));
        hf_url_decode(decoded_src, sizeof(decoded_src), src);
        hf_url_decode(decoded_dst, sizeof(decoded_dst), dst);
        if (hf_fm_copy(g_status.dir, decoded_src, decoded_dst) == 0)
            hf_respond_json(fd, 200, "{\"ok\":true}");
        else
            hf_respond_json(fd, 400, "{\"ok\":false,\"error\":\"cannot copy item (destination may exist)\"}");
    } else if (strcmp(method, "GET") == 0 && strncmp(path, "/api/package-info", 17) == 0) {
        char rel[512] = "", decoded[512], filepath[PATH_MAX];
        char *manifest = NULL;
        size_t manifest_length = 0;
        hf_get_query(path, "path", rel, sizeof(rel));
        hf_url_decode(decoded, sizeof(decoded), rel);
        size_t n = strlen(decoded);
        if (n < 4 || strcasecmp(decoded + n - 4, ".amr") != 0 ||
            hf_fm_resolve_file(g_status.dir, decoded, filepath, sizeof(filepath)) != 0) {
            hf_respond_json(fd, 400, "{\"ok\":false,\"error\":\"only regular .amr packages can be inspected\"}");
        } else if (hf_amr_read_manifest(filepath, &manifest, &manifest_length) != 0) {
            char msg[256];
            snprintf(msg, sizeof(msg), "{\"ok\":false,\"error\":\"cannot read AMR manifest (errno %d)\"}", errno);
            hf_respond_json(fd, 400, msg);
        } else {
            hf_respond_manifest(fd, manifest, manifest_length);
            free(manifest);
        }
    } else if (strcmp(method, "POST") == 0 && strncmp(path, "/api/install", 12) == 0) {
        char rel[512] = "", decoded[512], filepath[PATH_MAX];
        char self_update[8] = "";
        char *manifest = NULL;
        size_t manifest_length = 0;
        int appid_matches = 0;
        hf_get_query(path, "path", rel, sizeof(rel));
        hf_get_query(path, "selfUpdate", self_update, sizeof(self_update));
        hf_url_decode(decoded, sizeof(decoded), rel);
        size_t n = strlen(decoded);
        if (n < 4 || strcasecmp(decoded + n - 4, ".amr") != 0 ||
            hf_fm_resolve_file(g_status.dir, decoded, filepath, sizeof(filepath)) != 0) {
            hf_respond_json(fd, 400, "{\"ok\":false,\"error\":\"only regular .amr packages can be installed\"}");
        } else if (hf_amr_read_manifest(filepath, &manifest, &manifest_length) == 0) {
            appid_matches = hf_amr_manifest_appid_matches(
                manifest, manifest_length, HF_HYPERFILE_APP_ID);
            free(manifest);
            if (strcmp(self_update, "1") == 0 && !appid_matches) {
                hf_respond_json(fd, 400, "{\"ok\":false,\"error\":\"AMR App ID does not match HyperFile\"}");
            } else if (appid_matches || strcmp(self_update, "1") == 0) {
                if (hf_amr_start_update_from_path(filepath) != 0) {
                    char msg[256];
                    snprintf(msg, sizeof(msg), "{\"ok\":false,\"error\":\"cannot start HyperFile self-update (errno %d)\"}", errno);
                    hf_respond_json(fd, errno == EBUSY ? 409 : 400, msg);
                } else {
                    hf_respond_json(fd, 200, "{\"ok\":true,\"started\":true,\"updating\":true}");
                }
            } else if (hf_launch_amr_install(filepath) != 0) {
                char msg[256];
                snprintf(msg, sizeof(msg), "{\"ok\":false,\"error\":\"cannot execute miniapp_cli (errno %d)\"}", errno);
                hf_respond_json(fd, 500, msg);
            } else {
                hf_respond_json(fd, 200, "{\"ok\":true,\"started\":true,\"updating\":false}");
            }
        } else if (strcmp(self_update, "1") == 0) {
            hf_respond_json(fd, 400, "{\"ok\":false,\"error\":\"cannot verify HyperFile App ID\"}");
        } else if (hf_launch_amr_install(filepath) != 0) {
            char msg[256];
            snprintf(msg, sizeof(msg), "{\"ok\":false,\"error\":\"cannot execute miniapp_cli (errno %d)\"}", errno);
            hf_respond_json(fd, 500, msg);
        } else {
            hf_respond_json(fd, 200, "{\"ok\":true,\"started\":true}");
        }
    } else if (strcmp(method, "GET") == 0 && strncmp(path, "/status", 7) == 0) {
        char json[1280];
        pthread_mutex_lock(&g_lock);
        snprintf(json, sizeof(json),
                 "{\"ok\":true,\"running\":true,\"port\":%d,\"ip\":\"%s\","
                 "\"dir\":\"%s\",\"received\":%ld,\"lastFile\":\"%s\"}",
                 g_status.port, g_status.ip, g_status.dir,
                 g_status.received, g_status.last_file);
        pthread_mutex_unlock(&g_lock);
        hf_respond_json(fd, 200, json);
    } else if (strcmp(method, "PUT") == 0 && strcmp(path, "/api/update") == 0) {
        hf_handle_update(fd, headers, body_prefix, prefix_len, content_len);
    } else if (strcmp(method, "POST") == 0 && strcmp(path, "/api/update/confirm") == 0) {
        hf_handle_update_confirm(fd, headers);
    } else if (strcmp(method, "DELETE") == 0 && strcmp(path, "/api/update/preview") == 0) {
        hf_handle_update_cancel(fd, headers);
    } else if ((strcmp(method, "PUT") == 0 || strcmp(method, "POST") == 0) &&
               strncmp(path, "/upload", 7) == 0) {
        hf_handle_upload(fd, path, headers, body_prefix, prefix_len, content_len);
    } else {
        hf_respond_json(fd, 404, "{\"ok\":false,\"error\":\"not found\"}");
    }

    close(fd);
}

/* ---------------- 服务器循环与生命周期 ---------------- */

static void* hf_server_thread(void* arg)
{
    (void)arg;
    while (!g_stop) {
        int fd = accept(g_listen_fd, NULL, NULL);
        if (fd < 0) {
            if (g_stop)
                break;
            if (errno == EINTR)
                continue;
            /* 监听套接字异常：退避后继续 */
            usleep(200 * 1000);
            continue;
        }
        /* 防卡死：收发各 10 分钟超时（大文件慢传也够） */
        struct timeval tv = { 600, 0 };
        setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));
        setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof(tv));
        int nodelay = 1;
        setsockopt(fd, IPPROTO_TCP, TCP_NODELAY, &nodelay, sizeof(nodelay));

        struct sockaddr_in peer;socklen_t peer_len=sizeof(peer);char client_ip[64]="unknown";if(getpeername(fd,(struct sockaddr*)&peer,&peer_len)==0)inet_ntop(AF_INET,&peer.sin_addr,client_ip,sizeof(client_ip));hf_handle_conn(fd,client_ip); /* 内部会 close(fd) */
    }
    return NULL;
}

static void hf_ensure_access_code(void)
{
    char code[32]="";FILE *fp=fopen(UPDATE_TOKEN_FILE,"r");
    if(fp){if(fgets(code,sizeof(code),fp))code[strcspn(code,"\r\n")]=0;fclose(fp);}
    if(code[0]&&strlen(code)>=4)return;
    unsigned char r[4]={0};int fd=open("/dev/urandom",O_RDONLY);if(fd>=0){(void)read(fd,r,sizeof(r));close(fd);}
    unsigned value=((unsigned)r[0]<<24)|((unsigned)r[1]<<16)|((unsigned)r[2]<<8)|r[3];
    snprintf(code,sizeof(code),"%06u",value%1000000u);
    fp=fopen(UPDATE_TOKEN_FILE,"w");if(fp){fprintf(fp,"%s\n",code);fclose(fp);chmod(UPDATE_TOKEN_FILE,0600);}
}

int hf_server_start(int port, const char* upload_dir)
{
    pthread_mutex_lock(&g_lock);
    if (g_thread_started) {
        pthread_mutex_unlock(&g_lock);
        return 0; /* 已在跑 */
    }

    snprintf(g_status.dir, sizeof(g_status.dir), "%s", upload_dir);
    hf_ensure_access_code();
    g_status.port = port;
    g_status.received = 0;
    g_status.last_file[0] = '\0';
    hf_detect_ip(g_status.ip, sizeof(g_status.ip));
    g_stop = 0;

    int fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) {
        pthread_mutex_unlock(&g_lock);
        return -1;
    }
    int reuse = 1;
    setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof(reuse));

    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_ANY);
    addr.sin_port = htons((uint16_t)port);
    if (bind(fd, (struct sockaddr*)&addr, sizeof(addr)) != 0 || listen(fd, 8) != 0) {
        close(fd);
        pthread_mutex_unlock(&g_lock);
        return -1;
    }

    g_listen_fd = fd;
    if (pthread_create(&g_thread, NULL, hf_server_thread, NULL) != 0) {
        close(fd);
        g_listen_fd = -1;
        pthread_mutex_unlock(&g_lock);
        return -1;
    }
    g_thread_started = 1;
    g_status.running = 1;
    pthread_mutex_unlock(&g_lock);
    return 0;
}

int hf_server_stop(void)
{
    pthread_mutex_lock(&g_lock);
    if (!g_thread_started) {
        pthread_mutex_unlock(&g_lock);
        return 0;
    }
    g_stop = 1;
    if (g_listen_fd >= 0) {
        shutdown(g_listen_fd, SHUT_RDWR); /* wake a thread blocked in accept */
        close(g_listen_fd);
        g_listen_fd = -1;
    }
    pthread_mutex_unlock(&g_lock);

    pthread_join(g_thread, NULL);

    pthread_mutex_lock(&g_lock);
    g_thread_started = 0;
    g_status.running = 0;
    pthread_mutex_unlock(&g_lock);
    return 0;
}

void hf_server_status(hf_status_t* out)
{
    pthread_mutex_lock(&g_lock);
    *out = g_status;
    pthread_mutex_unlock(&g_lock);
}

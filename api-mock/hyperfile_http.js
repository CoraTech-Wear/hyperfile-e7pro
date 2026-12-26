/**
 * build:web 预览用 hyperfile_http mock（真机走 libjsapi_hyperfile_http.so）。
 *
 * 对端方法返回结构与 native 插件保持一致：
 *   devices()    -> [{id,name,ip,port,lastSeen}]
 *   peerBrowse/peerFetch/peerPush -> {ok:true,id}（仅入队，结果靠轮询取）
 *   peerListing()-> {ok,listing:{path,entries:[...]}} | {ok:false,pending:true} | {ok:false,error}
 *   peerJobs()   -> {ok:true,jobs:[{id,kind,status,peer,path,done,total,message}]}
 *   peerCancel() -> {ok:true}
 * 这里用虚拟时钟（按调用次数推进）模拟浏览完成与传输进度，不产生真实网络。
 */
let running = false;
let received = 3;
let seq = 0;

const FAKE_PEERS = [
  { id: 'mock-peer-a', name: '小雨的词典笔', ip: '192.168.1.241', port: 8080, lastSeen: 4 },
  { id: 'mock-peer-b', name: '客厅听力宝', ip: '192.168.1.244', port: 8080, lastSeen: 11 }
];

const FAKE_REMOTE = {
  path: '',
  entries: [
    { name: '英语学习', directory: true, size: 0 },
    { name: '课文朗读.mp3', directory: false, size: 3287040 },
    { name: '单词本.csv', directory: false, size: 20480 },
    { name: '会议记录.pdf', directory: false, size: 812032 }
  ]
};

/* browse 状态：null=从未浏览；否则 {calls, ok} —— 第 2 次轮询才完成 */
let browse = null;
/* jobs：id -> {kind,status,peer,path,done,total,ticks,message} */
const jobs = {};

function newId() {
  seq += 1;
  return 'job' + String(seq).padStart(4, '0');
}

function pushJob(kind, ip, port, path, total) {
  const id = newId();
  jobs[id] = {
    kind,
    status: 'running',
    peer: ip + ':' + port,
    path,
    done: 0,
    total,
    ticks: 0,
    message: ''
  };
  return id;
}

/* 每次 peerJobs 轮询推进一次进度，模拟从 running 收敛到 done。 */
function tickJobs() {
  Object.keys(jobs).forEach((id) => {
    const job = jobs[id];
    if (job.status !== 'running') return;
    job.ticks += 1;
    job.done = Math.min(job.total, Math.round((job.total * job.ticks) / 3));
    if (job.done >= job.total) {
      job.status = 'done';
      job.message = job.path.split('/').pop() || job.path;
    }
  });
}

export default {
  async start(port, dir) {
    running = true;
    return { running: true, port: port || 8080, ip: '192.168.1.233', dir, received };
  },
  async stop() {
    running = false;
    return { running: false, port: 8080, ip: '', dir: '', received };
  },
  async devices() { return running ? FAKE_PEERS.map((p) => ({ ...p })) : []; },
  async status() {
    return {
      running,
      port: 8080,
      ip: running ? '192.168.1.233' : '',
      dir: '/userdisk/Favorite/HyperFile',
      received,
      lastFile: '示例文档.pdf'
    };
  },
  async updateToken() { return '483920517'; },

  async peerBrowse(ip, port, code, dir) {
    if (!ip || !code) return { ok: false, error: '缺少地址或访问码' };
    browse = { calls: 0, dir: dir || '' };
    return { ok: true, id: newId() };
  },
  async peerListing() {
    if (!browse) return { ok: false, error: '尚未发起浏览' };
    browse.calls += 1;
    if (browse.calls < 2) return { ok: false, pending: true };
    return { ok: true, listing: { ...FAKE_REMOTE, path: browse.dir } };
  },
  async peerFetch(ip, port, code, remotePath) {
    if (!ip || !code || !remotePath) return { ok: false, error: '参数不完整' };
    const hit = FAKE_REMOTE.entries.find((e) => e.name === remotePath);
    const total = hit && !hit.directory ? hit.size : 65536;
    return { ok: true, id: pushJob('download', ip, port, remotePath, total) };
  },
  async peerPush(ip, port, code, localPath) {
    if (!ip || !code || !localPath) return { ok: false, error: '参数不完整' };
    return { ok: true, id: pushJob('upload', ip, port, localPath, 131072) };
  },
  async peerJobs() {
    tickJobs();
    return {
      ok: true,
      jobs: Object.keys(jobs).map((id) => {
        const job = jobs[id];
        return {
          id,
          kind: job.kind,
          status: job.status,
          peer: job.peer,
          path: job.path,
          done: job.done,
          total: job.total,
          message: job.message
        };
      })
    };
  },
  async peerCancel(id) {
    if (jobs[id] && jobs[id].status === 'running') jobs[id].status = 'canceled';
    return { ok: true };
  }
};

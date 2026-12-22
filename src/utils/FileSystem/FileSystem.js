/**
 * File access adapter for the dictionary-pen runtime.
 *
 * 优先级：
 *   1) 动态 `import('fs')` —— 笔上内置的 fs jsapi，或随 AMR 打包的
 *      libjsapi_fs.so（native/fs_plugin.c）注册的同名模块。
 *   2) `global.execShell`（PenMusic 文档化的可移植兜底）拼 shell 命令实现。
 *
 * 注意：`fs` 必须动态 import —— 静态 import 在模块缺失时会让整个模块链
 * 求值失败（页面白屏），动态 import 的异常可以捕获后走兜底。
 *
 * 对外导出：
 *   - fs              Promise 风格的 fs 兼容层（readdir/stat/exists/mkdir/rm/
 *                     unlink/readFile/writeFile），方法形状与原生模块一致
 *   - getFs()         返回实际生效的 fs 实现（原生或兜底）
 *   - readDirectory   fs.readdir(path, {withFileTypes:true}) 的别名
 *   - readTextFile    fs.readFile(path) 的别名
 *   - execShell       shell 桥（保留给需要命令级操作的调用方）
 */

// ---- 原生 fs 探测与统一入口 ----

let fsModuleState = undefined;

async function nativeFs() {
    if (fsModuleState !== undefined) return fsModuleState;
    try {
        const m = await import('fs');
        const mod = m && (m.default || m);
        if (mod && typeof mod.readdir === 'function') {
            fsModuleState = mod;
            return mod;
        }
    } catch (error) {
        // 由下方统一错误报告平台能力缺失。
    }
    fsModuleState = null;
    return null;
}

async function getFs() {
    const impl = await nativeFs();
    if (!impl) {
        throw new Error('当前设备未加载原生 fs JSAPI；已禁用 execShell 文件操作回退');
    }
    return impl;
}

async function copyPath(source, destination) {
    const native = await import('hyperfile_local_ops');
    const api = native && (native.default || native);
    if (!api || typeof api.copyPath !== 'function') {
        throw new Error('当前版本的 hyperfile_local_ops 不支持原生 copyPath');
    }
    return api.copyPath(source, destination);
}

async function renamePath(source, destination) {
    const native = await import('hyperfile_local_ops');
    const api = native && (native.default || native);
    if (!api || typeof api.renamePath !== 'function') {
        throw new Error('当前版本的 hyperfile_local_ops 不支持原生 renamePath');
    }
    return api.renamePath(source, destination);
}

async function removePath(path) {
    const native = await import('hyperfile_local_ops');
    const api = native && (native.default || native);
    const remove = api && (api.removePath || api.deletePath);
    if (typeof remove !== 'function') {
        throw new Error('当前版本的 hyperfile_local_ops 不支持原生 removePath');
    }
    return remove(path);
}

/** Promise 风格 fs 兼容层，形状与原生 fs 模块一致。 */
const fs = {
    readdir(path, options) {
        return getFs().then(impl => impl.readdir(path, options));
    },
    stat(path) {
        return getFs().then(impl => impl.stat(path));
    },
    exists(path) {
        return getFs().then(impl => impl.exists(path));
    },
    mkdir(path) {
        return getFs().then(impl => impl.mkdir(path));
    },
    rm(path) {
        return removePath(path);
    },
    unlink(path) {
        return removePath(path);
    },
    readFile(path) {
        return getFs().then(impl => impl.readFile(path));
    },
    async writeFile(path, data) {
        const impl = await getFs();
        if (typeof impl.writeFile === 'function') {
            return impl.writeFile(path, data);
        }

        // E7 Pro built-in fs may expose read/mkdir APIs without writeFile.
        // Use the uClibc-native local-ops JSAPI instead of shell redirection.
        let native;
        try {
            native = await import('hyperfile_local_ops');
        } catch (error) {
            throw new Error('当前设备的 fs 不支持 writeFile，且 hyperfile_local_ops 不可用：' +
                (error && error.message ? error.message : error));
        }
        const api = native && (native.default || native);
        if (!api || typeof api.writeTextFile !== 'function') {
            throw new Error('当前设备缺少文件写入能力：fs.writeFile / hyperfile_local_ops.writeTextFile');
        }
        return api.writeTextFile(path, String(data));
    }
};

async function readDirectory(path) {
    return (await getFs()).readdir(path, { withFileTypes: true });
}

async function readTextFile(path) {
    return (await getFs()).readFile(path);
}

export {
    fs,
    getFs,
    readDirectory,
    readTextFile,
    copyPath
};

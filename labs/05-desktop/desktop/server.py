"""A single local browser desktop and its own serial-connected QEMU instance."""
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
import json
import mimetypes
import os
from pathlib import Path
import select
import signal
import subprocess
import threading
import time
import webbrowser

ROOT = Path(__file__).resolve().parent
FILES = {'/': 'index.html', '/desk.css': 'desk.css', '/desk.js': 'desk.js',
         '/icons.js': 'icons.js', '/landscape.js': 'landscape.js'}
END = b'\n\rminiEuler # \x1e'

FS_ERRORS = {
    '1': '路径无效',
    '2': '路径不存在',
    '3': '目录已满（节点已用尽）',
    '4': '文件超过 4096 字节上限',
    '5': '内核内存不足',
    '6': '目录正在使用中或无法操作根目录',
    '7': '目标已存在',
    '8': '目标不是目录',
    '9': '目标是目录',
    '10': '目录非空',
    '11': '路径过长',
}


def require(test, message='请求格式无效'):
    if not test:
        raise ValueError(message)


def validate_path(path, allow_root=True):
    require(isinstance(path, str) and len(path) > 0, '路径不能为空')
    raw = path.encode()
    require(len(raw) < 256, '路径过长（最多 255 字节）')
    require(all(b > 32 and b != 127 for b in raw), '路径不能含空格或控制字符')
    if path == '/':
        require(allow_root, '不能对根目录执行此操作')
        return path
    for seg in path.split('/'):
        if seg == '' or seg in ('.', '..'):
            continue
        require(len(seg.encode()) <= 31, '单级名称最多 31 字节')
    return path


def join_path(parent, name):
    return '/' + name if parent == '/' else parent.rstrip('/') + '/' + name


def parse_err(reply):
    parts = reply.split(' ', 2)
    code = parts[1] if len(parts) > 1 else ''
    return FS_ERRORS.get(code, parts[2] if len(parts) > 2 else '文件系统操作失败')


class Guest:
    def __init__(self):
        self.lock = threading.Lock()
        self.proc = subprocess.Popen([
            'bash', 'tools/qemu.sh', 'out/desktop/miniEuler.elf'],
            stdin=subprocess.PIPE, stdout=subprocess.PIPE, start_new_session=True)
        self.ready = False
        try:
            self.receive()
            self.request(dict(op="mkdir", path="/Desktop"))
        except BaseException:
            self.close()
            raise

    def close(self):
        if self.proc.poll() is None:
            self.proc.terminate()
            try:
                self.proc.wait(5)
            except subprocess.TimeoutExpired:
                self.proc.kill()
                self.proc.wait()

    def receive(self):
        self.ready = False
        raw = bytearray()
        deadline = time.monotonic() + 60
        while not raw.endswith(END):
            if time.monotonic() > deadline or len(raw) > 65536:
                raise RuntimeError('串口超时，请重新启动桌面')
            if select.select([self.proc.stdout], [], [], .25)[0]:
                part = os.read(self.proc.stdout.fileno(), 16384)
                if not part:
                    raise RuntimeError('QEMU 已退出，请重新启动桌面')
                raw.extend(part)
        self.ready = True
        return bytes(raw[:-len(END)])

    def send(self, line):
        if not self.ready:
            raise RuntimeError('串口已断开，请重新启动桌面')
        payload = line.encode()
        require(0 < len(payload) <= 271 and all(c >= 32 and c != 127 for c in payload),
                '命令须为单行，最多 271 字节')
        self.proc.stdin.write(payload + b'\r')
        self.proc.stdin.flush()
        raw = self.receive()
        if not raw.startswith(payload):
            raise RuntimeError('串口回显异常')
        return raw[len(payload):].decode(errors='replace').replace('\n\r', '\n').removeprefix('\n')

    def request(self, obj):
        require(isinstance(obj, dict))
        op = obj.get('op')
        if op == 'cmd':
            line = obj.get('line')
            require(isinstance(line, str) and not line.startswith('@'))
            return self.send(line)
        if op == 'state':
            rows = self.send('@s').split('\n')
            require(rows and rows[0].startswith('state '), '内核没有返回状态')
            nums = list(map(int, rows[0].split()[1:]))
            tick, total, used, free, largest, peak, blocks = nums[:7]
            fs_ver, used_nodes, max_nodes, file_count, dir_count = nums[7:12]
            cwd = '/'
            task_start = 2
            if len(rows) > 1 and rows[1].startswith('cwd '):
                cwd = rows[1][4:]
                task_start = 3
            tasks = []
            for row in rows[task_start:]:
                if not row:
                    continue
                pid, name, status, base, eff, ticks = row.replace('\t\t', '\t').split('\t')
                tasks.append(dict(pid=int(pid), name=name, status=status, base=int(base),
                                  effective=int(eff), ticks=int(ticks)))
            return dict(tick=tick, total=total, used=used, free=free, largest=largest,
                        peak=peak, blocks=blocks, fsVersion=fs_ver, usedNodes=used_nodes,
                        maxNodes=max_nodes, fileCount=file_count, dirCount=dir_count,
                        cwd=cwd, tasks=tasks)
        if op == 'list':
            path = obj.get('path')
            cmd = '@l' if not path else '@l ' + validate_path(path)
            rows = self.send(cmd).split('\n')
            require(rows and rows[0], '内核没有返回目录信息')
            if rows[0].startswith('err '):
                raise ValueError(parse_err(rows[0]))
            require(rows[0].startswith('dir '), '目录响应格式无效')
            parts = rows[0].split(' ', 6)
            version, used_nodes, max_nodes, file_count, dir_count = map(int, parts[1:6])
            canon = parts[6]
            entries = []
            for row in rows[1:]:
                if not row:
                    continue
                kind, size, entry_ver, name = row.split('\t', 3)
                entries.append(dict(
                    name=name,
                    type='dir' if kind == 'd' else 'file',
                    size=int(size),
                    version=int(entry_ver),
                    path=join_path(canon, name),
                ))
            return dict(version=version, usedNodes=used_nodes, maxNodes=max_nodes,
                        fileCount=file_count, dirCount=dir_count, path=canon, entries=entries)
        if op == 'tree':
            path = obj.get('path')
            cmd = '@t /' if not path else '@t ' + validate_path(path)
            rows = self.send(cmd).split('\n')
            require(rows and rows[0], '内核没有返回目录树')
            if rows[0].startswith('err '):
                raise ValueError(parse_err(rows[0]))
            require(rows[0].startswith('tree '), '目录树响应格式无效')
            parts = rows[0].split(' ', 6)
            version, used_nodes, max_nodes, file_count, dir_count = map(int, parts[1:6])
            root_path = parts[6]
            stack = [root_path]
            nodes = []
            for row in rows[1:]:
                if not row:
                    continue
                depth_s, kind, size, entry_ver, name = row.split('\t', 4)
                depth = int(depth_s)
                while len(stack) > depth + 1:
                    stack.pop()
                parent = stack[-1]
                node_path = join_path(parent, name)
                if kind == 'd':
                    stack.append(node_path)
                nodes.append(dict(
                    name=name,
                    depth=depth,
                    type='dir' if kind == 'd' else 'file',
                    size=int(size),
                    version=int(entry_ver),
                    path=node_path,
                ))
            return dict(version=version, usedNodes=used_nodes, maxNodes=max_nodes,
                        fileCount=file_count, dirCount=dir_count, root=root_path, nodes=nodes)
        if op == 'stat':
            path = validate_path(obj.get('path') or obj.get('name'))
            reply = self.send('@i ' + path)
            if reply.startswith('err '):
                code = reply.split(' ', 2)[1]
                return dict(exists=False, code=int(code) if code.isdigit() else 2, error=parse_err(reply))
            require(reply.startswith('stat '), '状态响应格式无效')
            kind, size, ver, children, canon = reply.split(' ', 5)[1:]
            return dict(exists=True, type='dir' if kind == 'd' else 'file',
                        size=int(size), version=int(ver), childCount=int(children), path=canon)
        if op == 'cd':
            path = validate_path(obj.get('path') or '/')
            reply = self.send('@c ' + path)
            if reply.startswith('err '):
                raise ValueError(parse_err(reply))
            require(reply.startswith('ok '), '切换目录失败')
            parts = reply.split(' ', 2)
            return dict(version=int(parts[1]), cwd=parts[2])
        if op == 'mkdir':
            path = validate_path(obj.get('path'), allow_root=False)
            prefix = '@M ' if obj.get('parents') else '@m '
            reply = self.send(prefix + path)
            if reply.startswith('err '):
                raise ValueError(parse_err(reply))
            require(reply.startswith('ok '), '创建目录失败')
            parts = reply.split(' ', 2)
            return dict(version=int(parts[1]), path=parts[2])
        if op == 'remove':
            path = validate_path(obj.get('path') or obj.get('name'), allow_root=False)
            if obj.get('recursive'):
                prefix = '@R '
            elif obj.get('type') == 'dir':
                prefix = '@d '
            else:
                prefix = '@f '
            reply = self.send(prefix + path)
            if reply.startswith('err '):
                raise ValueError(parse_err(reply))
            require(reply.startswith('ok '), '删除失败')
            parts = reply.split(' ', 2)
            return dict(version=int(parts[1]), cwd=parts[2] if len(parts) > 2 else '/')
        if op == 'move':
            src = validate_path(obj.get('src'), allow_root=False)
            dst = validate_path(obj.get('dst'), allow_root=True)
            reply = self.send('@v ' + src + ' ' + dst)
            if reply.startswith('err '):
                raise ValueError(parse_err(reply))
            require(reply.startswith('ok '), '移动或重命名失败')
            parts = reply.split(' ', 2)
            return dict(version=int(parts[1]), cwd=parts[2] if len(parts) > 2 else '/')
        path = validate_path(obj.get('path') or obj.get('name'), allow_root=False)
        if op == 'read':
            result = self.send('@r ' + path)
            if result.startswith('err '):
                raise ValueError(parse_err(result))
            require(result.startswith('data '), '文件不存在')
            _, ver_s, hex_body = result.split(' ', 2)
            return dict(path=path, version=int(ver_s), text=bytes.fromhex(hex_body).decode())
        if op == 'save':
            text = obj.get('text')
            require(isinstance(text, str) and len(text.encode()) <= 4096 and
                    all(ord(c) >= 32 or c in '\t\n' for c in text), '文件最多 4096 字节，仅支持文本')
            require('original' in obj)
            require(obj['original'] is None or isinstance(obj['original'], str))
            old = self.send('@r ' + path)
            if obj['original'] is None:
                if old.startswith('err '):
                    raise ValueError(parse_err(old))
                require(old == 'missing', '同名文件已存在，请更换名称')
            else:
                if old.startswith('err '):
                    raise ValueError(parse_err(old))
                require(old.startswith('data '), '文件已改变，请重新打开或另存')
                _, old_ver, old_hex = old.split(' ', 2)
                require(old_hex == obj['original'].encode().hex(), '文件已改变，请重新打开或另存')
                if obj.get('originalVersion') is not None:
                    require(int(old_ver) == int(obj['originalVersion']), '文件已改变，请重新打开或另存')
            data = text.encode().hex()
            require(self.send('@b') == 'ok')
            for i in range(0, len(data), 200):
                require(self.send('@+' + data[i:i+200]) == 'ok', '串口写入失败，原文件已保留')
            result = self.send('@w ' + path)
            if not result.startswith('saved 0'):
                code = result.split()[1] if len(result.split()) > 1 else ''
                raise ValueError(FS_ERRORS.get(code, '目录已满或内存不足，未保存'))
            parts = result.split(' ', 4)
            return dict(
                path=parts[4] if len(parts) > 4 else path,
                fsVersion=int(parts[2]) if len(parts) > 2 else 0,
                version=int(parts[3]) if len(parts) > 3 else 0,
            )
        raise ValueError('未知操作')


class Desktop(BaseHTTPRequestHandler):
    def log_message(self, *args):
        pass

    def reply(self, body, mime, status=200):
        self.send_response(status)
        self.send_header('Content-Type', mime)
        self.send_header('Content-Length', str(len(body)))
        self.send_header('Cache-Control', 'no-store')
        self.send_header('X-Content-Type-Options', 'nosniff')
        self.send_header('Content-Security-Policy', "default-src 'self'; style-src 'self' 'unsafe-inline'; img-src 'self' data:; frame-ancestors 'none'; base-uri 'none'")
        self.end_headers()
        self.wfile.write(body)

    def do_GET(self):
        if self.headers.get('Host') != self.server.host or self.path not in FILES:
            return self.send_error(404)
        p = ROOT / FILES[self.path]
        self.reply(p.read_bytes(), mimetypes.guess_type(str(p))[0] + '; charset=utf-8')

    def do_POST(self):
        if (self.path != '/api' or self.headers.get('Host') != self.server.host or
                self.headers.get('Origin') != 'http://' + self.server.host or
                self.headers.get('Content-Type') != 'application/json'):
            return self.send_error(403)
        try:
            length = int(self.headers.get('Content-Length', 0))
            require(0 < length <= 65536)
            obj = json.loads(self.rfile.read(length))
            with self.server.vm.lock:
                value = self.server.vm.request(obj)
            self.reply(json.dumps({'value': value}).encode(), 'application/json')
        except (ValueError, TypeError, RuntimeError, OSError, AttributeError, IndexError) as exc:
            self.reply(json.dumps({'error': str(exc)}).encode(), 'application/json', 400)


if __name__ == '__main__':
    signal.signal(signal.SIGTERM, signal.default_int_handler)
    with ThreadingHTTPServer(('127.0.0.1', 0), Desktop) as http:
        http.host = '127.0.0.1:' + str(http.server_port)
        http.vm = Guest()
        try:
            url = 'http://' + http.host + '/'
            print(f'miniEuler Desktop  {url}\n按 Ctrl+C 关闭桌面及本次虚拟机。RAM 文件随之清空。', flush=True)
            if not os.environ.get('MINIEULER_NO_OPEN'):
                webbrowser.open(url)
            http.serve_forever()
        except KeyboardInterrupt:
            pass
        finally:
            http.vm.close()

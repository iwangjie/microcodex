import base64
import fcntl
import hashlib
import json
import os
import pty
import re
import select
import struct
import subprocess
import sys
import tempfile
import termios
import time
from http.server import HTTPServer, BaseHTTPRequestHandler
from pathlib import Path


class Responses(BaseHTTPRequestHandler):
    def do_POST(self):
        body = json.loads(self.rfile.read(int(self.headers['Content-Length'])))
        requests.append(body['input'])
        if len(requests) == 1:
            send('guide\r')
            wait('queued')
        text = '[点击查看](unsupported:preview)'
        if len(requests) == 2:
            text = '\n\n' + 'x' * 56 + text
        item = dict(type='message', role='assistant', content=[dict(type='output_text', text=text)])
        events = [dict(type='response.output_item.done', item=item),
                  dict(type='response.completed', response=dict(usage=dict(input_tokens=20)))]
        self.send_response(200)
        self.send_header('Content-Type', 'text/event-stream')
        self.end_headers()
        for event in events:
            self.wfile.write(('data: ' + json.dumps(event) + '\n\n').encode())


def send(text):
    os.write(master, text.encode())


def wait(text):
    deadline = time.monotonic() + 6
    while text.encode() not in output:
        if time.monotonic() >= deadline:
            raise AssertionError((text, output[-240:]))
        if select.select([master], [], [], 0.2)[0]:
            output.extend(os.read(master, 65536))


binary = Path(sys.argv[1]).resolve()
with tempfile.TemporaryDirectory() as home, HTTPServer(('127.0.0.1', 0), Responses) as server:
    server.timeout = 6
    requests = []
    output = bytearray()
    image = Path(__file__).resolve().parents[1] / 'assets/microcodex-splash-1.png'
    (Path(home) / 'test image.png').symlink_to(image)
    env = dict(HOME=home, CODEX_HOME=home, PATH=os.environ['PATH'], TERM='xterm-256color',
               REX_BLOCK='test', OSC7577_TOKEN='fixture', OPENAI_API_KEY='fixture',
               OPENAI_BASE_URL=f'http://127.0.0.1:{server.server_port}/v1')
    master, slave = pty.openpty()
    fcntl.ioctl(slave, termios.TIOCSWINSZ, struct.pack('HHHH', 24, 60, 0, 0))
    proc = subprocess.Popen([binary], cwd=home, env=env, stdin=slave, stdout=slave, stderr=slave,
                            start_new_session=True, preexec_fn=lambda: fcntl.ioctl(0, termios.TIOCSCTTY, 0))
    os.close(slave)
    try:
        wait('enter send')
        assert b'state=idle' in output and b'ctrl+v image' in output
        assert not list(Path(home, 'conversations').glob('*.jsonl'))
        assert b':argv=' not in output
        send('\x1b[200~test\\ image.png \x1b[201~\x07')
        wait('[Image 1]')
        send('inspect\r')
        wait('state=working')
        server.handle_request()
        server.handle_request()
        wait('state=done')
        wait('19;5H')
        body, digest = re.search(rb'\x1b]7577;(.+?):mac=([a-f0-9]{64})', output).groups()
        assert hashlib.sha256(body + b':fixture').hexdigest().encode() == digest
        argv = [base64.b64decode(arg).decode() for arg in body.split(b'argv=')[1].split(b',')]
        assert argv == [binary.name, 'resume', next(Path(home, 'conversations').glob('*.jsonl')).stem]
        content = requests[0][-1]['content']
        assert content[0]['text'] == '[Image 1]inspect'
        assert base64.b64decode(content[1]['image_url'].split(',')[1]) == image.read_bytes()
        assert requests[1][-1]['content'][0]['text'] == 'guide'
        send('\x1b[<0;4;19M\x1b[<0;4;19m')
        wait('Unsupported link')
        output.clear()
        send('/new\r/resume\r')
        wait('Resume conversation')
        output.clear()
        send('\r')
        wait('inspect')
        send('/resume missing\r')
        wait('was not found')
        send('continue\r')
        server.handle_request()
        wait('state=done')
        assert 'guide' in json.dumps(requests[-1])
        assert requests[-1][-1]['content'][0]['text'] == 'continue'
        output.clear()
        send('/new\r/resume ' + argv[-1] + '\r')
        wait(base64.b64encode(argv[-1].encode()).decode())
        send('followup\r')
        server.handle_request()
        wait('state=done')
        assert 'continue' in json.dumps(requests[-1][:-1])
        assert requests[-1][-1]['content'][0]['text'] == 'followup'
        send('\x11')
        wait('state=clear')
        assert b':clear=1:mac=' in output and proc.wait(5) == 0
        print('Rex status, resume, image, steering and link hit testing passed')
    finally:
        os.close(master)
        if proc.poll() is None:
            proc.kill()
            proc.wait()

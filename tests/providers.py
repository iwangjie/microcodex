import json
import os
import subprocess
import sys
import tempfile
import threading
from http.server import BaseHTTPRequestHandler, HTTPServer
from pathlib import Path


class Responses(BaseHTTPRequestHandler):
    def do_POST(self):
        body = json.loads(self.rfile.read(int(self.headers['Content-Length'])))
        self.server.calls.append((self.path, self.headers, body))
        text = 'summary-marker' if not body['tools'] else 'done'
        events = [
            {'type': 'response.output_text.delta', 'delta': text},
            {'type': 'response.output_item.done', 'item': {'type': 'message', 'role': 'assistant',
             'content': [{'type': 'output_text', 'text': text}]}},
            {'type': 'response.completed', 'response': {'usage': {'input_tokens': 100}}},
        ]
        if {'type': 'web_search'} in body['tools']:
            citation = dict(type='url_citation', url='https://example.org/source')
            events[1]['item']['content'][0]['annotations'] = [citation, citation, dict(type='url_citation', url='file:///tmp')]
            if len(self.server.calls) > 1:
                events.pop(0)
            events[:0] = [
                dict(type='response.web_search_call.in_progress', item_id='ws_1'),
                dict(type='response.output_item.done', item=dict(type='web_search_call', id='ws_1',
                     status='completed', action=dict(type='search', query='example'))),
            ]
        data = ''.join('data: ' + json.dumps(event) + '\n\n' for event in events).encode()
        self.send_response(200)
        self.send_header('Content-Type', 'text/event-stream')
        self.send_header('Content-Length', str(len(data)))
        self.end_headers()
        self.wfile.write(data)


def check(binary, mode):
    with tempfile.TemporaryDirectory() as home, HTTPServer(('127.0.0.1', 0), Responses) as server:
        server.calls = []
        base = f'http://127.0.0.1:{server.server_port}/v1'
        env = dict(HOME=home, CODEX_HOME=home, PATH=os.environ['PATH'], MICROCODEX_RETAINED_CONTEXT_TOKENS='1')
        config = Path(home) / '.config/microcodex/magpie.json'
        config.parent.mkdir(parents=True)
        settings = Path(home) / '.config/magpie/settings.json'
        settings.parent.mkdir()
        settings.write_text(json.dumps(dict(agentEfforts=dict(microcodex='low'))))
        config.write_text(json.dumps(dict(model='local/model', endpoint=base + '/responses', apiKey='plugin',
                                          models=[dict(slug='local/model', context_window=32)])))
        if mode != 'plugin':
            env['OPENAI_API_KEY'] = 'explicit'
        if mode == 'custom':
            env.update(OPENAI_BASE_URL=base + '/custom/', MICROCODEX_COMPACT_AT_TOKENS='32')
        threading.Thread(target=server.serve_forever, daemon=True).start()
        try:
            def run(*args):
                return subprocess.check_output([binary, *args], env=env, cwd=home, timeout=10, text=True).strip()

            if mode == 'search':
                env.update(OPENAI_BASE_URL=base, MICROCODEX_COMPACT_AT_TOKENS='10000')
                expected = 'done\nhttps://example.org/source'
                result = subprocess.run([binary, '--model', 'oaisb/gpt-6.3-astra', 'seed'], env=env, cwd=home,
                                        timeout=10, capture_output=True, text=True, check=True)
                assert result.stdout.strip() == expected, result.stdout
                assert '[tool web_search completed] example' in result.stderr, result.stderr
                session = next((Path(home) / 'conversations').glob('*.jsonl')).stem
                assert run('show', session).count('https://example.org/source') == 1
                assert run('resume', session, 'continue') == expected
                assert len(server.calls) == 2
                replay = server.calls[1][2]['input']
                assert any(item['type'] == 'web_search_call' for item in replay)
                assert not any(item['type'] == 'function_call_output' for item in replay)
                assert any(tool['type'] == 'function' for tool in server.calls[0][2]['tools'])
                env['MICROCODEX_WEB_SEARCH'] = '0'
                assert run('--model', 'gpt-5', 'disabled') == 'done'
                env['MICROCODEX_WEB_SEARCH'] = '1'
                assert run('--model', 'custom/model', 'enabled') == expected
                print('native search, citations and replay passed')
                return

            args = ['--model', 'custom/model'] if mode == 'custom' else []
            assert run(*args, 'seed') == 'done'
            effort = server.calls[0][2]['reasoning']['effort']
            assert effort == ('medium' if mode == 'custom' else 'low'), effort
            session = next((Path(home) / 'conversations').glob('*.jsonl')).stem
            assert run('resume', session, 'continue') == 'done'
            assert len(server.calls) == 3
            for path, headers, body in server.calls:
                assert path == ('/v1/custom/responses' if mode == 'custom' else '/v1/responses')
                assert headers['Authorization'] == ('Bearer plugin' if mode == 'plugin' else 'Bearer explicit')
                assert 'ChatGPT-Account-ID' not in headers
                assert body['model'] == ('custom/model' if mode == 'custom' else 'local/model')
            assert not server.calls[1][2]['tools']
            assert 'summary-marker' in json.dumps(server.calls[2][2]['input'])
            assert 'seed' in run('show', session)
            if mode == 'plugin':
                settings.write_text(json.dumps(dict(agentEfforts=dict(microcodex='high'))))
                assert run('new') == 'done'
                assert server.calls[-1][2]['reasoning']['effort'] == 'high'
                env['MICROCODEX_EFFORT'] = 'medium'
                assert run('override') == 'done'
                assert server.calls[-1][2]['reasoning']['effort'] == 'medium'
                assert run('--effort', 'low', 'explicit') == 'done'
                assert server.calls[-1][2]['reasoning']['effort'] == 'low'
            print(mode, 'compaction passed')
        finally:
            server.shutdown()


for provider in ['plugin', 'key', 'custom', 'search']:
    check(Path(sys.argv[1]).absolute(), provider)

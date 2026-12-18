import json
import os
import shlex
import subprocess
import sys
import tempfile
import time
from pathlib import Path


binary = Path(sys.argv[1]).resolve()
with tempfile.TemporaryDirectory() as home:
    directory = Path(home, 'conversations')
    directory.mkdir()
    for name, year in [('saved', 2024), ('empty', 2025)]:
        records = [dict(type='conversation', version=1, id=name, created_at=f'{year}-01-01T00:00:00Z',
                        working_directory=home, model='local/model')]
        if name == 'saved':
            records.append(dict(type='turn', id='first', number=1, items=[
                dict(type='message', role='user', content=[dict(type='input_text', text='history question')]),
                dict(type='message', role='assistant', content=[dict(type='output_text', text='history answer')]),
            ]))
        (directory / (name + '.jsonl')).write_text(''.join(json.dumps(record) + '\n' for record in records))

    def tmux(*args):
        return subprocess.check_output(['tmux', '-S', home + '/socket', *args], text=True)

    def visible(*texts):
        deadline = time.monotonic() + 4
        while time.monotonic() < deadline:
            screen = tmux('capture-pane', '-p')
            if all(text in screen for text in texts):
                return screen
            time.sleep(0.05)
        raise AssertionError((texts, screen))

    command = shlex.join(['env', '-i', 'PATH=' + os.environ['PATH'], 'HOME=' + home, 'CODEX_HOME=' + home,
                          'TERM=xterm-256color', 'OPENAI_API_KEY=fixture', 'OPENAI_BASE_URL=http://127.0.0.1:1/v1',
                          str(binary)])
    tmux('-f', '/dev/null', 'new-session', '-d', '-x', '100', '-y', '24', '-c', home, command)
    try:
        visible('enter send')
        assert len(list(directory.glob('*.jsonl'))) == 2
        tmux('send-keys', '/resume', 'Enter')
        picker = visible('Resume conversation')
        tmux('send-keys', 'Enter')
        visible('history question', 'history answer')
        assert 'history question' in picker and 'empty' not in picker
        tmux('send-keys', '/new', 'Enter', '/resume empty', 'Enter')
        visible('No saved messages')
        tmux('send-keys', '/resume saved', 'Enter')
        visible('history question', 'history answer')
        print('Picker and direct resume both render user and assistant messages')
        assert len(list(directory.glob('*.jsonl'))) == 2
    finally:
        tmux('kill-server')

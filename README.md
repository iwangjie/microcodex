<p align="center"><strong>MicroCodex</strong> is an ultra-lightweight coding agent that runs locally in your terminal.
<p align="center">
  <img src="assets/microcodex-splash-1.png" alt="MicroCodex splash" width="60%" />
</p>
</br>
MicroCodex is written in C++23 and provides one-shot prompts, an interactive terminal UI, local coding tools, durable conversations, and automatic context compaction.
</p>

---

## Quickstart

### Installing and running MicroCodex

Build this fork from a checkout with submodules. The install commands replace both user-local executables. Back up any existing installation first.

```shell
git submodule update --init --recursive
make -j8
make test
python3 tests/providers.py build/microcodex
mkdir -p ~/.local/bin
install -m 755 build/microcodex ~/.local/bin/microcodex
install -m 755 build/microcodex ~/.local/bin/microcodex-magpie
```

If you already selected a model in Magpie → Agents → MicroCodex, run `microcodex`. To register the agent for the first time, run `magpie plugin add ./microcodex.agent.js` and select a model. Keep the plugin file in place.

Press Enter during a turn to steer the next model request. Running tools finish first. Unconsumed messages return to the input when the turn ends.

When idle, type `/resume` to browse saved conversations. Use ↑ and ↓ to select, Enter to resume, or Esc to cancel. `/resume ID` opens a conversation directly. Both restore its working directory and saved model unless `--model` overrides the model.

GPT-5 and GPT-6 families, `gpt-4o` and `gpt-4.1` offer the Responses API `web_search` tool by default. The model decides when to search. Searches run on the provider, may incur charges and require gateway support. Set `MICROCODEX_WEB_SEARCH=0` to disable search or `MICROCODEX_WEB_SEARCH=1` to enable it for another model. Context summaries never use tools.

### Rex

Launch `mc` inside Rex to see turn status, pending guidance and a short title from the latest prompt. Background alerts follow Rex's Activity notification preferences. Set `MICROCODEX_NO_ANIMATION=1` to skip the startup sweep.

To enable shortcuts and automatic resume, put `mc` on PATH as a symlink to `microcodex`, copy `rex.lua` to `~/.config/rex/microcodex.lua` and add `dofile(os.getenv("HOME") .. "/.config/rex/microcodex.lua")` to `~/.config/rex/init.lua`. Run `rex config check` and `rex config reload`. Press Ctrl+B, then M for a new tab, G for the next MicroCodex pane, or U to choose a saved conversation with `fzf`. Rex can restore saved conversations under your home directory. Running commands and unsent drafts are not restored.

Click a Markdown link to open a website or a supported local document or media file. Drag files into the terminal to insert paths. With a single PNG, JPEG or WebP path in the composer, press Ctrl+G to attach it. Ctrl+V attaches a clipboard image on macOS. Images up to 3 MiB each are sent with the next message and stored in local history. Use a model that accepts images.

### API keys and local routing

`microcodex` uses the local Magpie endpoint, model and context limits from `~/.config/microcodex/magpie.json`. Keep this file private. `OPENAI_API_KEY` overrides the gateway key. Without a plugin configuration, supply a gateway key through `OPENAI_API_KEY` and run `microcodex --model provider/model`. The default base URL is `http://127.0.0.1:3425/v1`.

To use a different Responses API service, set both `OPENAI_BASE_URL` and `OPENAI_API_KEY` and specify `--model`. The client appends `/responses` and uses the same service for context summaries. Set `MICROCODEX_COMPACT_AT_TOKENS` for models with a smaller context window. `microcodex-magpie` always uses the plugin settings and ignores these endpoint and key overrides.

### Using MicroCodex with your ChatGPT plan

After login, use `MICROCODEX_PROVIDER=oauth microcodex` to select subscription credentials explicitly.

Run `microcodex login` and open the displayed URL in your browser. On a remote or headless machine, run `microcodex login --device-auth` and enter the displayed one-time code at the verification URL. MicroCodex stores the resulting OAuth credentials under `$CODEX_HOME`, or `~/.codex` when `CODEX_HOME` is unset.

You can then start an interactive session or pass a one-shot prompt:

```shell
microcodex
microcodex "Find the failing test, fix it, and run the relevant test suite"
```

To choose how hard the model thinks, pass `--effort` or set `MICROCODEX_EFFORT`
(the flag wins when both are given):

```shell
microcodex --effort high "Find the failing test, fix it, and run the relevant test suite"
```

Accepted values are `none`, `minimal`, `low`, `medium`, `high`, `xhigh`, `max`,
`ultra`, and `persistent`; the default is `medium`. Empty or unknown values are
rejected with an error. The value is sent to the API as the request's
`reasoning.effort` field, the same field the official Codex client uses.

> [!WARNING]
> MicroCodex is not a sandbox. Before starting the user's shell, it applies a
> simple lexical denylist that blocks forced file removal (`rm -f`/`rm -rf`),
> `git reset --hard`, forced `git clean`, `git checkout --`, disk-formatting
> tools, and shutdown commands. This guard is not a shell parser and is not a
> complete security boundary: commands that do not match the denylist and all
> file operations run with the same permissions as the MicroCodex process.

### Global instructions

Instructions for every project go in `$CODEX_HOME/AGENTS.md`, or
`~/.codex/AGENTS.md` when `CODEX_HOME` is unset, the same file Codex reads.
`AGENTS.override.md` in the same directory takes its place when it exists.
The file is read at startup and sent with every request; at most 32 KiB of it
is used.

### Using Codex skills

MicroCodex discovers the same filesystem skills installed for Codex under
`$CODEX_HOME/skills`, or `~/.codex/skills` when `CODEX_HOME` is unset. Each
skill must have a `SKILL.md` with YAML frontmatter containing a `name` and
`description`. Skill metadata is added to the agent instructions at session
startup; the complete skill is read only when its name or description matches
the task.

### Building from source

Building requires a C++23 compiler and `make`. TLS comes from BearSSL, vendored as a git submodule with termbox2 and md4c.

```shell
git clone --recurse-submodules https://github.com/paoloanzn/microcodex.git
cd microcodex
make
```

The executable is written to `build/microcodex`. Run the test suite with `make test`.

`make` links the system's C and C++ libraries. The Linux release executables come from `make static` instead: one static file on musl and LLVM's libc++, which loads no shared library and so keeps a session's memory around 1 MiB. It needs [zig](https://ziglang.org) 0.14.1 for its bundled clang (`make static ZIG=/path/to/zig` when `zig` is not on `PATH`) and writes `build/static/microcodex`; `make test-static` tests it.

## Known bugs and issues

- [View all issues](https://github.com/paoloanzn/microcodex/issues)
- MCP support is not implemented yet.
- Text cannot currently be copied from the terminal while using MicroCodex.
- The bash safety gate is a lexical denylist, not a complete safe-command policy or sandbox; indirect or unrecognized destructive commands may not be blocked.

## Docs

- [**CLI usage**](#using-microcodex-with-your-chatgpt-plan)
- [**Installing & building**](#installing-and-running-microcodex)
- [**Tests**](tests/TESTS.md)
- [**Full documentation**](docs/README.md): architecture, data structures, file formats and the command-line reference

This repository is licensed under the [Apache-2.0 License](LICENSE).

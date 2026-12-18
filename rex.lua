local terminal = "com.superlogical.terminal"

rex.set("resume.trust.microcodex", {
  command = { { "mc", "microcodex", "microcodex-magpie" }, "resume", rex.match.uuid },
  dir = "~",
})

local function launch(command)
  local process = rex.block.call(terminal, "process", {})
  rex.session.new_window{
    layout = rex.layout.block{
      flavor = terminal .. ".shell",
      options = { command = command, cwd = process.foreground and process.foreground.cwd },
    },
  }
end

rex.action{
  name = "mc_new", title = "MicroCodex · New",
  run = function() launch({ "mc" }) end,
}

rex.action{
  name = "mc_resume", title = "MicroCodex · Resume",
  run = function()
    launch({ "/bin/sh", "-c", [=[
      choice=$(mc list | fzf --prompt='Resume › ' --with-nth=2..) || exit
      exec mc resume "${choice%%[[:space:]]*}"
    ]=] })
  end,
}

rex.action{
  name = "mc_next", title = "MicroCodex · Next",
  run = function(ctx)
    local blocks = rex.session.list_blocks{}.blocks
    local start = 0
    for index, block in ipairs(blocks) do
      if block.block_id == ctx.block_id then start = index end
    end
    for offset = 1, #blocks do
      local block = blocks[(start + offset - 1) % #blocks + 1]
      if block.placement == "placed" and block.creator_name == terminal then
        local ok, status = pcall(rex.block.call, terminal, "program_status", { block_id = block.block_id })
        if ok then
          for _, record in ipairs(status.records or {}) do
            if record.app == "microcodex" then
              rex.session.focus_block{ block_id = block.block_id }
              return
            end
          end
        end
      end
    end
  end,
}

rex.bind("ctrl+b>m", "mc_new")
rex.bind("ctrl+b>g", "mc_next")
rex.bind("ctrl+b>u", "mc_resume")

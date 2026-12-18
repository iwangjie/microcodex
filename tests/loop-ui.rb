#!/usr/bin/env ruby
# frozen_string_literal: true

# Drives /loop through the real terminal UI. The mock server checks that the
# prompt repeats after the first completed turn, holds the second turn open,
# and observes the interrupt that stops the loop.

require "io/console"
require "pty"
require "timeout"

abort "usage: loop-ui.rb APP MOCK_DIR" unless ARGV.length == 2

app, mock_dir = ARGV
ENV["TERM"] = "xterm-256color" if ENV["TERM"].to_s.empty?

PTY.spawn(app) do |reader, writer, pid|
  writer.winsize = [24, 100]
  output = +""
  mutex = Mutex.new
  drain = Thread.new do
    loop do
      chunk = reader.readpartial(4096)
      mutex.synchronize { output << chunk }
    end
  rescue EOFError, Errno::EIO
    nil
  end

  type = lambda do |text|
    writer.write(text)
    writer.flush
    sleep 0.1
  end

  wait_for_text = lambda do |text|
    Timeout.timeout(5) { sleep 0.02 until mutex.synchronize { output.include?(text) } }
  end
  wait_for_text.call("\x1b[?2004h")

  type.call("/loop\r")
  wait_for_text.call("Usage: /loop <prompt>")
  type.call("/loop say hi\r")
  Timeout.timeout(10) { sleep 0.02 until File.exist?(File.join(mock_dir, "request-2.txt")) }
  Timeout.timeout(10) { sleep 0.02 until File.exist?(File.join(mock_dir, "loop-ready")) }
  wait_for_text.call("Loop partial")
  type.call("\x1b")
  wait_for_text.call("Turn interrupted")
  Timeout.timeout(10) { sleep 0.02 until File.exist?(File.join(mock_dir, "interrupt-observed")) }
  type.call("/quit\r")
  _, status = Timeout.timeout(5) { Process.wait2(pid) }
  drain.join
  exit(status.exitstatus || 1)
end
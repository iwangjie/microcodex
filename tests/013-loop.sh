#!/bin/sh
# shellcheck disable=SC2154 # run.sh sets tests_run before sourcing this file.

loop_home=$TEST_WORKDIR/loop-home
write_test_credentials "$loop_home" || exit 1

mock_number=$((tests_run + 2))
mock_dir=$TEST_WORKDIR/mock-$mock_number
expect_process "T13.1: /loop repeats its prompt after each completed turn and stops on interrupt" 0 \
    run_with_mock loop env CODEX_HOME="$loop_home" PATH="$TEST_BIN_DIR:$PATH" \
        "$RUBY" "$TEST_DIR/loop-ui.rb" microcodex "$mock_dir" <<'STDOUT' 3<<'STDERR'
STDOUT
STDERR
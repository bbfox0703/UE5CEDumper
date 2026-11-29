@echo off
:: >> This file MUST stay CRLF. cmd.exe resolves `goto :label` by SEEKING to a byte
::    offset, so LF endings shift every offset and the label is never found. Pinned by
::    .gitattributes (`*.cmd`/`*.bat` -> eol=crlf); see its comment for the repro.
:: Toolchain bootstrap launcher. Two lines of dispatch on purpose -- the logic lives in
:: tools\bootstrap.py, because an unsigned create-heavy .ps1 is the exact shape Bitdefender
:: ATD quarantined six files over on this machine (docs/working-lessons.md §3.8). A .cmd
:: that only forwards arguments is not that shape.
::
:: Reasoning for every tool: docs\toolchain.md
::
::   bootstrap.cmd                     detect and report, install NOTHING (default)
::   bootstrap.cmd --dry-run           print the exact commands it would run
::   bootstrap.cmd --install           install the missing pieces (some need an elevated shell)
::   bootstrap.cmd --verify            ...and run the gates afterwards
::   bootstrap.cmd --tiers build       only what is needed to compile
::   bootstrap.cmd --tiers build,gates,re,live,contrib      everything
chcp 65001 >nul
where uv >nul 2>&1 || (
  echo(
  echo   uv was not found. It runs the repo's Python and downloads Python 3.12 itself.
  echo   Install it first:  winget install --id astral-sh.uv --exact
  echo   Then open a new shell and re-run this script. See docs\toolchain.md section 3.
  echo(
  exit /b 10
)
uv run --no-project --python 3.12 python "%~dp0tools\bootstrap.py" %*

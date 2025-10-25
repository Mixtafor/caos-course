from __future__ import annotations

import os.path

from typing import List, Optional
from pydantic import Field
from checker.plugins import PluginABC, PluginOutput
from checker.plugins.scripts import RunScriptPlugin


class RunPytestPlugin(RunScriptPlugin):
    """Plugin for running Makefile task."""

    name = "test_task"

    class Args(PluginABC.Args):
        cwd: str
        libc_prohibited_functions: List[str] = Field(default=[])


    def _run(self, args: Args, *, verbose: bool = False) -> PluginOutput:
        if args.libc_prohibited_functions:
            content = "#include <unistd.h>\n#include <signal.h>\n"
            for fn in args.libc_prohibited_functions:
                content += "void {0}() {{ const char msg[] = \"call to libc function '{0}' is prohibited\\n\"; write(2, msg, sizeof(msg) - 1); raise(SIGABRT); }}\n".format(fn)

            with open(os.path.join(args.cwd, "libc_restrict.c"), "w") as f:
                f.write(content)

            run_script_args = RunScriptPlugin.Args(
                origin=args.cwd,
                script="gcc -shared libc_restrict.c -fno-builtin -o libc_restricter.so",
            )
            result = super()._run(run_script_args, verbose=verbose)

        run_script_args = RunScriptPlugin.Args(
            origin=args.cwd,
            script="make clean; make",
        )
        result = super()._run(run_script_args, verbose=verbose)

        return result

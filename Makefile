# Shortcuts for Unreal/Tools/verify.py, which owns the list of checks.
VERIFY := python3 -B Unreal/Tools/verify.py

.PHONY: check check-fast check-engine setup doctor fmt

# What pre-push and GitHub run
check:
	@$(VERIFY) core

# What pre-commit runs
check-fast:
	@$(VERIFY) fast

# Needs Unreal Engine. Close the editor first.
check-engine:
	@$(VERIFY) engine

# Load the pinned rules and turn on the git hooks
setup:
	@$(VERIFY) setup

doctor:
	@$(VERIFY) doctor

fmt:
	@cargo fmt --manifest-path Unreal/Bridge/Cargo.toml

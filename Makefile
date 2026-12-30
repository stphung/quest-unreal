# Shortcuts for Unreal/Tools/verify.py, which owns the list of checks.
PYTHON ?= $(if $(filter Windows_NT,$(OS)),py -3,python3)
VERIFY := $(PYTHON) -B Unreal/Tools/verify.py

# For make release. STEAM_APP is the app's number in Steamworks, and 0 builds without Steam.
EDITION ?= playtest
STEAM_APP ?= 0

.PHONY: check check-fast check-engine smoke release setup doctor fmt

# What pre-push and GitHub run
check:
	@$(VERIFY) core

# What pre-commit runs
check-fast:
	@$(VERIFY) fast

# Needs Unreal Engine. Close the editor first.
check-engine:
	@$(VERIFY) engine

# Compile the game and play a throwaway hero offscreen. A push that changes the
# engine's inputs needs this. Close the editor first.
smoke:
	@$(VERIFY) --strict --only smoke

# Smoke test, then package and check the game for this Mac or PC. Uploads nothing.
release: smoke
	@$(PYTHON) -B Unreal/Tools/release.py build --edition $(EDITION) --steam-app $(STEAM_APP)

# Load the pinned rules and turn on the git hooks
setup:
	@$(VERIFY) setup

doctor:
	@$(VERIFY) doctor

fmt:
	@cargo fmt --manifest-path Unreal/Bridge/Cargo.toml

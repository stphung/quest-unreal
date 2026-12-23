"""Treat lost symbols and misread game data as failures in visual playtests."""

_FAULTS = (
    "Error:",
    "Fatal error",
    "Ensure condition failed",
    "LogJson: Warning:",
    "Could not find Glyph Index",
)


def has_presentation_error(text: str) -> bool:
    """Accept a log line for diagnostics, or a whole capture log."""
    return any(marker in text for marker in _FAULTS)

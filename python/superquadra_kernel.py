"""
Backwards-compatibility shim for legacy scripts importing `superquadra_kernel`.
All commands and v4.0.0 enhancements are re-exported directly from `bim_kernel`.
"""

from bim_kernel import *  # noqa: F401,F403

#!/usr/bin/env python3
"""Run only the native Saturn controller protocol verification."""
import sys
from check_saturn_host import main
if __name__=='__main__':
    sys.argv += ['--only','controllers']
    main()

import sys
sys.dont_write_bytecode = True
from workspace_audit import main

if __name__ == '__main__':
    raise SystemExit(main('postflight'))

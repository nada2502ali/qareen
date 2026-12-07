# Test fixtures

These are throwaway keys, generated for the host test suite only. They sign
nothing outside `host/tests`, they are not compiled into firmware, and they are
not the repository deploy key (that key lives only in the operator's SSH
directory and never enters this tree). Their whole purpose is to let the crypto
and evidence tests run without a device or a network.

If you are reading this because a secret scanner flagged `*.key.pem` here: the
flag is expected. Rotating them is harmless, just regenerate and re-run
`make -C host/tests test`.

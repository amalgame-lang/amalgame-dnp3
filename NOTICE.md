# NOTICE — amalgame-dnp3

## Authorship

Copyright 2026 Bastien Mouget. Part of the
[Amalgame](https://github.com/amalgame-lang/Amalgame) ecosystem.
External contributions are paused at the ecosystem level; see the
main repo's `CONTRIBUTING.md` for the policy.

AI tools (Anthropic Claude) were used during development. Per the
project's authorship policy, AI is treated as a tool, not a
co-author at law.

## Protocol reference

Implements DNP3 (IEEE 1815 : data link, transport and application
layers, over TCP) from the public descriptions of the protocol. No
third-party code : neither opendnp3 nor any other DNP3 library is used.
opendnp3 (Apache 2.0) is used by the tests only, as an independent
implementation to check against ; it is built from its sources by the
test, and is not distributed, nor linked into the package.

## Licence

Apache License 2.0. See `LICENSE` for the full text.

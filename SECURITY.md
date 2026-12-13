# Security policy

This project is an experimental instrument driver and research tooling. It
talks to USB hardware with user privileges and has no network-facing
component.

## Reporting a vulnerability

Please report security issues **privately** by email to
<tmiguel@ubu.es>, or through GitHub's
[private vulnerability reporting](https://github.com/telmomm/sigrok-tiepie/security/advisories/new).
Do not open a public issue. You should receive an answer within two weeks.

Relevant examples: memory-safety bugs in the driver or tools reachable from
a malicious USB device, or tools that could leak private data (USB payloads,
serial numbers) despite their documented behaviour.

## Supported versions

Only the latest commit on `main` is supported.

#!/bin/sh
set -eu
cd "$(dirname "$0")"
{
  sed -n '/^\/\/ BEGIN AreaIdentifier/,/^\/\/ END AreaIdentifier/p' XRInput.swift
  sed -n '/^\/\/ BEGIN StaffGrammar/,/^\/\/ END StaffGrammar/p' XRInput.swift
  cat cases.txt
  cat <<'SWIFT'
let limit = Int(SAO_CONTROL_CAPACITY)
for n in 1..<limit { precondition(menuAreaID(UInt64(n)) == Float(n)) }
for n in [0, -1, limit, limit + 1] { precondition(menuAreaID(n) == 0) }
precondition(menuAreaID(UInt64.max) == 0)
print("Spatial controls 1...\(limit-1) passed, including both grab bars and every map marker")
SWIFT
} | xcrun swift -import-objc-header ../../Source/AincradOptics/Public/InteractionLimit.h -

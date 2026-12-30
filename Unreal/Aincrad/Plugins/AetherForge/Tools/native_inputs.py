"""Collect project-local C++ sources for the small AF cache builders."""
from pathlib import Path
import re

INCLUDE=re.compile(rb'^[ \t]*#[ \t]*include[ \t]*([^\r\n]+)',re.M)
LITERAL=re.compile(rb'([<"])([^">]+)[">]')


def sources(entries,search):
    """Follow literal includes across all branches, including shared .inl and .def files."""
    todo=list(entries)
    found=set()
    while todo:
        path=todo.pop().resolve()
        if path in found:continue
        found.add(path)
        for raw in INCLUDE.findall(path.read_bytes()):
            match=LITERAL.match(raw)
            if not match:
                raise ValueError(f'Expected a literal include for AF cache input {path}: {raw!r}')
            quote,key=match.groups()
            folders=(path.parent,*search) if quote==b'"' else search
            name=key.decode('utf-8')
            for folder in folders:
                other=folder/name
                if other.is_file():
                    todo.append(other)
                    break
            else:
                if quote==b'"':raise FileNotFoundError(f'{path} includes {name}')
    return found

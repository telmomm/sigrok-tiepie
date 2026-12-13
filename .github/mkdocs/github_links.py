"""MkDocs hook: point links to repository files outside docs/ at GitHub.

The Markdown in docs/ is also read on GitHub, where links such as
`../research/x.md` work. On the site those files do not exist, so rewrite
them to https://github.com/<repo>/blob/main/<path> (tree/ for folders).
"""

import posixpath
import re

LINK = re.compile(r"(\]\()([^)\s]+)(\))")


def on_page_markdown(markdown, page, config, files):
    repo = config["repo_url"].rstrip("/")
    base = posixpath.dirname(page.file.src_uri)

    def fix(match):
        target = match.group(2)
        if re.match(r"^[a-z]+:|^#|^/", target):
            return match.group(0)
        path, _, anchor = target.partition("#")
        resolved = posixpath.normpath(posixpath.join("docs", base, path))
        if resolved.startswith("docs/"):
            return match.group(0)
        kind = "tree" if path.endswith("/") or "." not in posixpath.basename(path) else "blob"
        url = f"{repo}/{kind}/main/{resolved}" + (f"#{anchor}" if anchor else "")
        return match.group(1) + url + match.group(3)

    return LINK.sub(fix, markdown)

#!/usr/bin/env python3
"""
SAO 项目全景 Wiki 离线本地浏览服务（零第三方依赖）。
为什么用实时 Markdown 渲染服务而非静态复制 HTML：
1) 遵循项目“单一真值”规范，直接读取 docs/wiki/*.md、spatial_data.json 与仓库内受控源码/截图；
2) 所有静态文件读取都经目录黑名单、后缀白名单与分块流式传输隔离，防止暴露 .git / Local.xcconfig 或大文件 OOM；
3) 内置离线矢量 SVG Mermaid 渲染器与晴空液态玻璃 2D 阅读模板，与 3D 空间沙盘保持统一美学与双向深链。
"""
from __future__ import annotations
import argparse
import concurrent.futures
import datetime
import hashlib
import html
import http.server
import json
import mimetypes
import os
import pathlib
import re
import shutil
import socket
import sys
import tempfile
import textwrap
import threading
import time
import urllib.parse

# 显式补齐 ES Module 与常见文本 MIME（带 UTF-8），避免 Safari 严格校验报错或源码预览中文乱码
mimetypes.add_type("application/javascript; charset=utf-8", ".js")
mimetypes.add_type("application/javascript; charset=utf-8", ".mjs")
mimetypes.add_type("application/json; charset=utf-8", ".json")
mimetypes.add_type("text/css; charset=utf-8", ".css")
mimetypes.add_type("image/svg+xml", ".svg")
mimetypes.add_type("application/wasm", ".wasm")

WIKI_DIR = pathlib.Path(__file__).resolve().parent
REPO_ROOT = WIKI_DIR.parent.parent
SPATIAL_JSON = WIKI_DIR / "spatial_data.json"
SCRIPT_PATH = pathlib.Path(__file__).resolve()
SCRIPT_HASH = hashlib.sha256(SCRIPT_PATH.read_bytes()).hexdigest()[:16]

# 多线程写 spatial_data.json 互斥锁，避免并发 POST 产生覆盖或丢失更新
SPATIAL_LOCK = threading.RLock()

# 禁止暴露的目录与敏感文件名（全小写存储并按 .lower() 匹配，防 macOS APFS 大小写不敏感绕过）
DENY_DIR_NAMES = {
    ".git", ".asset-gm", ".godot", ".workbuddy", ".vscode", ".cursor",
    "intermediate", "deriveddatacache", "saved", "binaries", "build",
    "node_modules", "__pycache__",
}
DENY_FILE_NAMES = {
    "local.xcconfig", ".ds_store", "export_presets.cfg", ".env", ".env.local",
}
ALLOWED_EXTLESS_FILES = {"license", "readme", "notice", "copying"}
SOURCE_VIEW_EXTS = {
    ".h", ".hpp", ".inl", ".cpp", ".c", ".cc", ".mm", ".m", ".cs", ".swift",
    ".py", ".zsh", ".sh", ".command", ".usf", ".ush",
    ".uproject", ".cfg", ".ini", ".toml", ".yaml", ".yml",
    ".txt", ".xml", ".metal",
}
ALLOWED_STATIC_EXTS = SOURCE_VIEW_EXTS | {
    ".md", ".html", ".htm", ".css", ".js", ".mjs", ".json", ".svg",
    ".png", ".jpg", ".jpeg", ".webp", ".gif", ".ico", ".wasm", ".woff2", ".mp4",
}
MAX_STATIC_BYTES = 50 * 1024 * 1024  # 50 MB 上限，配合流式发送杜绝大文件 OOM

# POST /api/spatial/civilization 严格白名单与格式校验
HEX_COLOR_RE = re.compile(r"^#[0-9a-fA-F]{6}$")
ALLOWED_CIV_STATUS = {"implemented", "draft", "concept", "planned"}
CIV_FIELD_MAX_LEN = {
    "name": 60,
    "subtitle": 140,
    "status": 24,
    "statusLabel": 48,
    "color": 7,
    "accentColor": 7,
    "rimColor": 7,
    "motif": 32,
    "livingStyle": 1000,
    "resourceLoop": 1000,
    "interFloorFlow": 1000,
    "signatureTwist": 1000,
    "notes": 2000,
}

# 左侧固定导航栏（采用统一线性 SVG 图标键名，杜绝廉价彩色 Emoji 混杂）
NAV_ITEMS = [
    ("README.md", "从这里开始", "home", "/#tower"),
    ("知识库.md", "知识库与分类", "book", "/#brain"),
    ("residents.html", "居民塔罗牌", "layers", "/#node-characters"),
    ("渲染与角色术语.md", "渲染与角色术语", "radar", "/#brain"),
    ("游戏内功能与系统全景.md", "玩法与操作", "layers", "/#tour-3"),
    ("GM全景汇总.md", "GM 和地图", "sliders", "/#gm"),
    ("复验手册.md", "复验手册", "shield", "/#node-engineering"),
]

SVG_ICONS = {
    "cube": '<svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.8" stroke-linecap="round" stroke-linejoin="round"><path d="M12 2 3 7v10l9 5 9-5V7z"/><path d="M3 7l9 5 9-5"/><path d="M12 12v10"/></svg>',
    "home": '<svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.8" stroke-linecap="round" stroke-linejoin="round"><path d="M3 10.5 12 3l9 7.5"/><path d="M5 9.5V20h14V9.5"/></svg>',
    "sliders": '<svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.8" stroke-linecap="round" stroke-linejoin="round"><line x1="4" y1="6" x2="20" y2="6"/><circle cx="9" cy="6" r="2"/><line x1="4" y1="12" x2="20" y2="12"/><circle cx="15" cy="12" r="2"/><line x1="4" y1="18" x2="20" y2="18"/><circle cx="11" cy="18" r="2"/></svg>',
    "layers": '<svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.8" stroke-linecap="round" stroke-linejoin="round"><polygon points="12 2 2 7 12 12 22 7 12 2"/><polyline points="2 12 12 17 22 12"/><polyline points="2 17 12 22 22 17"/></svg>',
    "radar": '<svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.8" stroke-linecap="round" stroke-linejoin="round"><circle cx="12" cy="12" r="9"/><circle cx="12" cy="12" r="4"/><line x1="12" y1="12" x2="18.5" y2="5.5"/></svg>',
    "book": '<svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.8" stroke-linecap="round" stroke-linejoin="round"><path d="M4 5.5A2.5 2.5 0 0 1 6.5 3H20v17H6.5A2.5 2.5 0 0 0 4 22z"/><path d="M4 5.5V20"/></svg>',
    "shield": '<svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.8" stroke-linecap="round" stroke-linejoin="round"><path d="M12 3 4 6.5v5.5c0 5 3.4 8.6 8 10 4.6-1.4 8-5 8-10V6.5z"/><path d="m9 12 2 2 4-4"/></svg>',
    "sun": '<svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.8" stroke-linecap="round" stroke-linejoin="round"><circle cx="12" cy="12" r="4"/><path d="M12 2v2M12 20v2M4.9 4.9l1.4 1.4M17.7 17.7l1.4 1.4M2 12h2M20 12h2M4.9 19.1l1.4-1.4M17.7 6.3l1.4-1.4"/></svg>',
    "search": '<svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.8" stroke-linecap="round" stroke-linejoin="round"><circle cx="11" cy="11" r="7"/><line x1="20" y1="20" x2="16.2" y2="16.2"/></svg>',
    "code": '<svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.8" stroke-linecap="round" stroke-linejoin="round"><polyline points="16 18 22 12 16 6"/><polyline points="8 6 2 12 8 18"/></svg>',
}

# 端口探测短 TTL 缓存，防止前端高频刷新导致重复建连
_GM_CACHE = {"ts": 0.0, "data": None}
_GM_CACHE_LOCK = threading.Lock()
ALLOW_REMOTE_WRITES = False


def get_spatial_meta() -> dict:
    """从单一真值 spatial_data.json 读取版本基线与更新时间，杜绝 2D 模板硬编码漂移。"""
    try:
        with SPATIAL_LOCK:
            data = json.loads(SPATIAL_JSON.read_text(encoding="utf-8"))
        meta = data.get("meta") or {}
        return {
            "baseline": str(meta.get("baseline", "UE 5.9.0")),
            "updatedAt": str(meta.get("updatedAt", "")),
            "title": str(meta.get("title", "SAO · 项目全景 Wiki")),
        }
    except Exception:
        return {"baseline": "UE 5.9.0", "updatedAt": "", "title": "SAO · 项目全景 Wiki"}


def resolve_safe_repo_file(raw_rel: str, allow_wiki_shorthand: bool = False) -> tuple[pathlib.Path | None, str | None, int]:
    """
    安全解析仓库内文件：
    1) 阻止空字节、路径穿越、符号链接逃逸、隐藏目录与敏感文件名；
    2) 限制允许的静态扩展名，确保不泄露仓库构建产物或本机私钥。
    """
    if not isinstance(raw_rel, str) or "\x00" in raw_rel:
        return None, None, 400
    clean = raw_rel.lstrip("/")
    if not clean:
        clean = "docs/wiki/spatial.html"
    elif allow_wiki_shorthand and ".." not in pathlib.PurePosixPath(clean).parts:
        candidate_wiki = WIKI_DIR / clean
        if candidate_wiki.is_file() and not (REPO_ROOT / clean).is_file():
            clean = f"docs/wiki/{clean}"

    try:
        target = (REPO_ROOT / clean).resolve()
        rel = target.relative_to(REPO_ROOT)
    except (ValueError, OSError):
        return None, None, 403

    # 拦截所有敏感目录与点开头隐藏路径段（全部 .lower() 防 macOS APFS 大小写绕过）
    for part in rel.parts[:-1]:
        low = part.lower()
        if low in DENY_DIR_NAMES or part.startswith("."):
            return None, None, 403
    low_name = target.name.lower()
    if low_name in DENY_FILE_NAMES or target.name.startswith("."):
        return None, None, 403

    if not target.is_file():
        return None, rel.as_posix(), 404

    ext = target.suffix.lower()
    if ext:
        # Additional file types are limited to the documented project resources.
        audio_dir = pathlib.PurePosixPath("Unreal/Aincrad/Docs/声音")
        extra = (
            (ext == ".csv" and rel.parent in (audio_dir / "清单", audio_dir / "换音清单"))
            or (ext == ".wav" and rel.parent == audio_dir / "试听")
            or rel.as_posix() == "Unreal/Aincrad/Art/Score/welcome.csv"
            or (ext in {".def", ".glsl", ".cjs"} and rel.parts[:3] in {
                ("Unreal", "Aincrad", "Plugins"), ("Unreal", "Aincrad", "Validation")
            })
        )
        if not extra and ext not in ALLOWED_STATIC_EXTS:
            return None, rel.as_posix(), 403
    elif low_name not in ALLOWED_EXTLESS_FILES:
        # 无扩展名文件严格走白名单，禁止默认放行二进制或未知敏感文件
        return None, rel.as_posix(), 403

    return target, rel.as_posix(), 200


def strip_md_syntax(text: str) -> str:
    """剥离行内 Markdown 语法，供生成干净的标题锚点 slug、TOC 文案与页面标题使用。"""
    s = re.sub(r"!\[([^\]]*)\]\([^)]+\)", r"\1", text)
    s = re.sub(r"\[([^\]]+)\]\([^)]+\)", r"\1", s)
    s = re.sub(r"`+([^`]+)`+", r"\1", s)
    s = re.sub(r"[*_~]+", "", s)
    s = re.sub(r"<br\s*/?>", " ", s, flags=re.IGNORECASE)
    return s.strip()


def make_unique_slug(raw_title: str, seen: dict[str, int]) -> str:
    """生成稳定、去重、与 GFM 兼容的标题锚点 ID。"""
    plain = strip_md_syntax(raw_title).lower()
    base = re.sub(r"[^\w\u4e00-\u9fff-]+", "-", plain).strip("-") or "section"
    count = seen.get(base, 0)
    seen[base] = count + 1
    return base if count == 0 else f"{base}-{count}"


def extract_first_h1(md_text: str, fallback: str) -> str:
    """跳过围栏代码块提取首个真正的一级标题，避免把代码块内 # 注释误作页面标题。"""
    in_fence = False
    for line in md_text.splitlines():
        st = line.strip()
        if st.startswith("```"):
            in_fence = not in_fence
            continue
        if not in_fence:
            m = re.match(r"^#\s+(.+)$", st)
            if m:
                return strip_md_syntax(m.group(1))
    return fallback


def resolve_web_href(raw_url: str, current_rel: str) -> str:
    """
    将 Markdown 中的 URL 转换为安全可点击的链接：
    - 仅白名单放行 http/https/mailto 与纯页内 # 锚点；
    - 严禁 javascript:/data:/vbscript:/file: 逃逸，仓库外路径统一降级为 #。
    """
    raw_url = raw_url.strip()
    if not raw_url or "\x00" in raw_url or "\uE000" in raw_url:
        return "#"
    if raw_url.startswith("#"):
        return raw_url

    parts = urllib.parse.urlsplit(raw_url)
    scheme = parts.scheme.lower()
    if scheme in ("http", "https", "mailto"):
        return raw_url
    if scheme:
        # 拒绝 javascript:, data:, vbscript:, file: 等一切非白名单协议
        return "#"

    path_part = parts.path
    frag = parts.fragment
    query = parts.query
    decoded = urllib.parse.unquote(path_part)
    if "\x00" in decoded:
        return "#"

    if decoded.startswith("/"):
        target = (REPO_ROOT / decoded.lstrip("/")).resolve()
    else:
        base_dir = (REPO_ROOT / current_rel).parent
        target = (base_dir / decoded).resolve()

    try:
        rel_to_repo = target.relative_to(REPO_ROOT).as_posix()
    except ValueError:
        return "#"

    if target.is_dir() and (target / "README.md").is_file():
        rel_to_repo = (target / "README.md").relative_to(REPO_ROOT).as_posix()
    if rel_to_repo in ("", "."):
        url = "/"
    else:
        encoded = "/".join(urllib.parse.quote(seg) for seg in rel_to_repo.split("/"))
        url = f"/{encoded}"
    if query:
        url += f"?{query}"
    if frag:
        url += f"#{frag}"
    return url


def _esc_attr(val: str) -> str:
    """转义 HTML 属性值（避免对已转义 &amp;/&lt;/&gt; 重复转义，同时严格转义双单引号防属性注入）。"""
    return val.replace('"', "&quot;").replace("'", "&#39;")


def _find_balanced_url(text: str, open_paren_idx: int) -> tuple[str, int] | None:
    """解析支持一层平衡括号的 Markdown 链接目标，如 Wikipedia 的 ...(novel)。"""
    n = len(text)
    if open_paren_idx >= n or text[open_paren_idx] != "(":
        return None
    depth = 0
    i = open_paren_idx + 1
    while i < n:
        ch = text[i]
        if ch == "\\" and i + 1 < n:
            i += 2
            continue
        if ch == "(":
            depth += 1
        elif ch == ")":
            if depth == 0:
                return text[open_paren_idx + 1:i], i
            depth -= 1
        i += 1
    return None


def render_inline(text: str, current_rel: str) -> str:
    """
    高鲁棒行内 Markdown 渲染：
    - 支持多反引号行内代码、反斜杠转义、安全 <br> 白名单、平衡括号 URL、删除线 ~~；
    - 严禁 alt 属性双引号逃逸 XSS 与算术乘法公式（如 64*z+x,64*frame+y）被误吞为斜体；
    - 链接与图片先通过私用区哨兵占位，避免后续粗体/斜体正则破坏已生成的 HTML 标签属性。
    """
    tokens: list[str] = []

    def stash(html_snippet: str) -> str:
        idx = len(tokens)
        tokens.append(html_snippet)
        return f"\uE000T{idx}\uE001"

    # 1) 处理反斜杠转义（放在反引号前，使 \`not code\` 不再误触发代码段）
    text = re.sub(r"\\([\\`*_{}\[\]()#+\-.!|~])", lambda m: stash(html.escape(m.group(1), quote=True)), text)

    # 2) 提取多反引号行内代码 `` `code` `` / `` ``a`b`` ``
    def repl_code(m: re.Match) -> str:
        inner = m.group(2)
        if len(inner) >= 2 and inner.startswith(" ") and inner.endswith(" ") and inner.strip():
            inner = inner[1:-1]
        return stash(f"<code>{html.escape(inner, quote=True)}</code>")

    text = re.sub(r"(`+)([\s\S]+?)\1", repl_code, text)

    # 3) 白名单允许安全自闭合换行 <br> / <br/>（修复动作清单与表格中 78 处字面 <br> 穿帮）
    text = re.sub(r"<br\s*/?>", lambda _: stash("<br>"), text, flags=re.IGNORECASE)

    # 4) 统一转义其余原始 HTML 特殊字符（含引号）
    text = html.escape(text, quote=True)

    # 5) 扫描并占位：[![alt](img)](href) 、 ![alt](img) 、 [label](href)
    def replace_links_and_images(s: str) -> str:
        out = []
        i = 0
        n = len(s)
        while i < n:
            # 5a) 图片套链接 [![alt](img)](href)
            if s.startswith("[![", i):
                alt_end = s.find("](", i + 3)
                if alt_end != -1:
                    img_res = _find_balanced_url(s, alt_end + 1)
                    if img_res and img_res[1] + 2 < n and s[img_res[1] + 1:img_res[1] + 3] == "](":
                        href_res = _find_balanced_url(s, img_res[1] + 2)
                        if href_res:
                            alt_raw = s[i + 3:alt_end]
                            img_src = resolve_web_href(html.unescape(img_res[0]), current_rel)
                            href = resolve_web_href(html.unescape(href_res[0]), current_rel)
                            snippet = (
                                f'<a class="img-link" href="{_esc_attr(html.escape(href, quote=True))}" '
                                f'data-lightbox="{_esc_attr(html.escape(img_src, quote=True))}">'
                                f'<img src="{_esc_attr(html.escape(img_src, quote=True))}" '
                                f'alt="{_esc_attr(alt_raw)}" loading="lazy"></a>'
                            )
                            out.append(stash(snippet))
                            i = href_res[1] + 1
                            continue

            # 5b) 普通图片 ![alt](img)
            if s.startswith("![", i):
                alt_end = s.find("](", i + 2)
                if alt_end != -1:
                    img_res = _find_balanced_url(s, alt_end + 1)
                    if img_res:
                        alt_raw = s[i + 2:alt_end]
                        img_src = resolve_web_href(html.unescape(img_res[0]), current_rel)
                        snippet = (
                            f'<img class="wiki-img" src="{_esc_attr(html.escape(img_src, quote=True))}" '
                            f'alt="{_esc_attr(alt_raw)}" loading="lazy" '
                            f'data-lightbox="{_esc_attr(html.escape(img_src, quote=True))}">'
                        )
                        out.append(stash(snippet))
                        i = img_res[1] + 1
                        continue

            # 5c) 普通链接 [label](href)
            if s[i] == "[":
                # 查找配对的 ]（跳过哨兵）
                close_b = s.find("](", i + 1)
                if close_b != -1 and "[" not in s[i + 1:close_b]:
                    href_res = _find_balanced_url(s, close_b + 1)
                    if href_res:
                        label_raw = s[i + 1:close_b]
                        href = resolve_web_href(html.unescape(href_res[0]), current_rel)
                        # 允许链接文字内含粗体/斜体
                        label_fmt = _apply_emphasis(label_raw)
                        ext = ' target="_blank" rel="noopener noreferrer"' if href.startswith(("http://", "https://")) else ""
                        snippet = f'<a href="{_esc_attr(html.escape(href, quote=True))}"{ext}>{label_fmt}</a>'
                        if href.startswith("/"):
                            local = urllib.parse.unquote(urllib.parse.urlsplit(href).path).lstrip("/")
                            # Finder bundles, private source archives and directories are local paths.
                            if local and ((REPO_ROOT / local).is_dir() or local.endswith((".xz", ".glb"))):
                                snippet = f'{label_fmt} <code>{html.escape(local)}</code>'
                        out.append(stash(snippet))
                        i = href_res[1] + 1
                        continue

            out.append(s[i])
            i += 1
        return "".join(out)

    def _apply_emphasis(s: str) -> str:
        # 删除线 ~~text~~
        s = re.sub(r"~~(?!\s)(.+?)(?<!\s)~~", r"<del>\1</del>", s)
        # 粗体 **text**（允许内部嵌套斜体 *x*）
        s = re.sub(r"\*\*(?!\s)(.+?)(?<!\s)\*\*", r"<strong>\1</strong>", s)
        # 斜体 *text*：禁止字母/数字紧邻两侧的算术乘号（如 64*z+x,64*frame+y），避免破坏数学公式
        s = re.sub(r"(?<![\w*])\*(?!\s|\*)([^\n*]+?)(?<!\s)\*(?![\w*])", r"<em>\1</em>", s)
        return s

    text = replace_links_and_images(text)
    text = _apply_emphasis(text)

    # 多轮还原嵌套哨兵（带索引越界保护，防止正文恰好含私用区模式触发 IndexError）
    def _restore_tok(m: re.Match) -> str:
        idx = int(m.group(1))
        return tokens[idx] if 0 <= idx < len(tokens) else m.group(0)

    for _ in range(3):
        if "\uE000T" not in text:
            break
        text = re.sub(r"\uE000T(\d+)\uE001", _restore_tok, text)
    return text


def render_mermaid_svg(src: str) -> str:
    """
    纯离线零依赖 Mermaid flowchart 矢量 SVG 渲染器。
    为什么内置轻量化 SVG 渲染器：
    遵循离线秒开与零外网 CDN 原则，将调研报告等文档中的 flowchart LR/TD 直接绘成精致矢量流程图，
    彻底告别大屏裸奔出 <br/> 源码，同时保留可折叠源码供复制复用。
    """
    lines = [ln.strip() for ln in src.splitlines() if ln.strip() and not ln.strip().startswith("%%")]
    if not lines:
        return ""
    header = re.match(r"^(?:flowchart|graph)\s+(LR|RL|TD|TB)\b", lines[0], re.IGNORECASE)
    if not header:
        return ""

    direction = header.group(1).upper()
    nodes: dict[str, list[str]] = {}
    order: list[str] = []
    edges: list[tuple[str, str, str]] = []

    def ensure_node(nid: str, raw_label: str | None = None) -> None:
        if nid not in nodes:
            order.append(nid)
            nodes[nid] = [nid]
        if raw_label is not None:
            clean = raw_label.strip().strip('"').strip("'")
            parts = [p.strip() for p in re.split(r"<br\s*/?>|\\n", clean, flags=re.IGNORECASE) if p.strip()]
            nodes[nid] = parts or [nid]

    node_def_re = re.compile(r"^([A-Za-z0-9_]+)\s*(?:\[\s*(.+?)\s*\]|\(\s*(.+?)\s*\)|\{\s*(.+?)\s*\})\s*$")
    for ln in lines[1:]:
        if "-->" in ln or "-.->" in ln or "==>" in ln:
            # 支持链式 A --> B --> C 或带边标签 A -->|文本| B
            segs = re.split(r"\s*(?:-->|-\.->|==>)\s*", ln)
            parsed_ids = []
            for seg in segs:
                edge_lbl = ""
                if seg.startswith("|"):
                    m_lbl = re.match(r"^\|([^|]+)\|\s*(.*)$", seg)
                    if m_lbl:
                        edge_lbl = m_lbl.group(1).strip()
                        seg = m_lbl.group(2).strip()
                m_nd = node_def_re.match(seg)
                if m_nd:
                    nid = m_nd.group(1)
                    lbl = m_nd.group(2) or m_nd.group(3) or m_nd.group(4) or nid
                    ensure_node(nid, lbl)
                else:
                    nid = re.sub(r"[^A-Za-z0-9_]", "", seg)
                    if not nid:
                        continue
                    ensure_node(nid)
                parsed_ids.append((nid, edge_lbl))
            for k in range(len(parsed_ids) - 1):
                edges.append((parsed_ids[k][0], parsed_ids[k + 1][0], parsed_ids[k + 1][1]))
        else:
            m_nd = node_def_re.match(ln)
            if m_nd:
                nid = m_nd.group(1)
                lbl = m_nd.group(2) or m_nd.group(3) or m_nd.group(4) or nid
                ensure_node(nid, lbl)

    if not order:
        return ""

    # 计算每个节点的清晰尺寸（宽屏阅读放大卡片与字号，并生成唯一 marker ID 避免同页多图冲突）
    accents = ["#166fa8", "#0d9488", "#6a5bc2", "#d97706", "#dc2626", "#2563eb"]
    marker_id = "mm-arrow-" + hashlib.md5(src.encode("utf-8", errors="ignore")).hexdigest()[:8]
    is_horiz = direction in ("LR", "RL")
    node_w = 248 if is_horiz else 360
    gap = 38 if is_horiz else 36
    pad_x, pad_y = 16, 16

    boxes: dict[str, tuple[float, float, float, float]] = {}
    max_h = 0.0
    heights = {}
    for nid in order:
        lns = nodes[nid]
        h = 30 + len(lns) * 24
        heights[nid] = h
        if h > max_h:
            max_h = h

    if is_horiz:
        seq = list(reversed(order)) if direction == "RL" else order
        total_w = pad_x * 2 + len(seq) * node_w + max(0, len(seq) - 1) * gap
        total_h = pad_y * 2 + max_h + 6
        for idx, nid in enumerate(seq):
            x = pad_x + idx * (node_w + gap)
            y = pad_y + (max_h - heights[nid]) / 2 + 2
            boxes[nid] = (x, y, node_w, heights[nid])
    else:
        total_w = pad_x * 2 + node_w + 28
        cur_y = pad_y
        for nid in order:
            boxes[nid] = (pad_x + 14, cur_y, node_w, heights[nid])
            cur_y += heights[nid] + gap
        total_h = cur_y - gap + pad_y

    svg_parts = [
        f'<svg class="mermaid-svg" viewBox="0 0 {total_w:.0f} {total_h:.0f}" '
        f'width="{total_w:.0f}" height="{total_h:.0f}" role="img" aria-label="流程架构图">',
        "<defs>",
        f'<marker id="{marker_id}" viewBox="0 0 10 10" refX="8.5" refY="5" markerWidth="7" markerHeight="7" orient="auto-start-reverse">'
        '<path d="M 1 1.5 L 9 5 L 1 8.5 z" fill="var(--mm-edge, #357eb3)"/></marker>',
        "</defs>",
    ]

    # 先绘制连接线与箭头
    for u, v, elbl in edges:
        if u not in boxes or v not in boxes:
            continue
        ux, uy, uw, uh = boxes[u]
        vx, vy, vw, vh = boxes[v]
        if is_horiz:
            x1, y1 = (ux + uw, uy + uh / 2) if ux <= vx else (ux, uy + uh / 2)
            x2, y2 = (vx - 4, vy + vh / 2) if ux <= vx else (vx + vw + 4, vy + vh / 2)
            mx = (x1 + x2) / 2
            svg_parts.append(
                f'<path d="M {x1:.1f} {y1:.1f} C {mx:.1f} {y1:.1f}, {mx:.1f} {y2:.1f}, {x2:.1f} {y2:.1f}" '
                f'fill="none" stroke="var(--mm-edge, #357eb3)" stroke-width="2.2" marker-end="url(#{marker_id})"/>'
            )
        else:
            x1, y1 = ux + uw / 2, uy + uh
            x2, y2 = vx + vw / 2, vy - 4
            my = (y1 + y2) / 2
            svg_parts.append(
                f'<path d="M {x1:.1f} {y1:.1f} C {x1:.1f} {my:.1f}, {x2:.1f} {my:.1f}, {x2:.1f} {y2:.1f}" '
                f'fill="none" stroke="var(--mm-edge, #357eb3)" stroke-width="2.2" marker-end="url(#{marker_id})"/>'
            )
        if elbl:
            tx, ty = (x1 + x2) / 2, (y1 + y2) / 2 - 6
            svg_parts.append(
                f'<text x="{tx:.1f}" y="{ty:.1f}" text-anchor="middle" font-size="12" '
                f'fill="var(--muted, #526d82)">{html.escape(elbl)}</text>'
            )

    # 再绘制圆角玻璃卡片节点与顶色条（提供 CSS fallback 防止 3D 内嵌弹窗缺变量退化纯黑）
    for idx, nid in enumerate(order):
        x, y, w, h = boxes[nid]
        acc = accents[idx % len(accents)]
        svg_parts.append(
            f'<g class="mm-node">'
            f'<rect x="{x:.1f}" y="{y:.1f}" width="{w:.1f}" height="{h:.1f}" rx="12" '
            f'fill="var(--mm-card, rgba(255,255,255,0.95))" stroke="var(--mm-border, rgba(24,66,102,0.22))" stroke-width="1.3"/>'
            f'<rect x="{x:.1f}" y="{y:.1f}" width="{w:.1f}" height="5" rx="2.5" fill="{acc}"/>'
        )
        lns = nodes[nid]
        start_y = y + 31
        for li, line_txt in enumerate(lns):
            weight = "700" if li == 0 else "500"
            fsize = "14.5" if li == 0 else "12.8"
            fill = "var(--text, #13273a)" if li == 0 else "var(--muted, #526d82)"
            svg_parts.append(
                f'<text x="{x + w / 2:.1f}" y="{start_y + li * 24:.1f}" text-anchor="middle" '
                f'font-size="{fsize}" font-weight="{weight}" fill="{fill}">{html.escape(line_txt)}</text>'
            )
        svg_parts.append("</g>")

    svg_parts.append("</svg>")
    return (
        '<div class="mermaid-card">'
        '<div class="mermaid-head"><span class="mermaid-badge">架构流程图</span>'
        '<details class="mermaid-src"><summary>查看 Mermaid 源码</summary>'
        f'<pre><code>{html.escape(src)}</code></pre></details></div>'
        f'<div class="mermaid-canvas">{"".join(svg_parts)}</div>'
        "</div>"
    )


HEADING_RE = re.compile(r"^(#{1,6})\s+(.+)$")
HR_RE = re.compile(r"^(?:(?:\s*-){3,}|(?:\s*\*){3,}|(?:\s*_){3,})\s*$")
LIST_ITEM_RE = re.compile(r"^(\s*)([-*+]|\d+\.)\s+(.*)$")
ALERT_RE = re.compile(r"^\[!(NOTE|TIP|IMPORTANT|WARNING|CAUTION)\]\s*(.*)$", re.IGNORECASE)


def _is_table_sep(line: str) -> bool:
    s = line.strip().strip("|").strip()
    if not s or "-" not in s:
        return False
    return all(re.match(r"^:?-{1,}:?$", part.strip()) for part in s.split("|"))


def _split_table_row(line: str) -> list[str]:
    """按字符扫描拆分 GFM 表格行，正确保留反引号代码段内的 | 与转义 \\|。"""
    s = line.strip()
    if s.startswith("|"):
        s = s[1:]
    if s.endswith("|") and not s.endswith("\\|"):
        s = s[:-1]
    cells = []
    buf = []
    in_code = False
    code_ticks = 0
    i = 0
    n = len(s)
    while i < n:
        ch = s[i]
        if ch == "\\" and not in_code and i + 1 < n and s[i + 1] == "|":
            buf.append("|")
            i += 2
            continue
        if ch == "`":
            j = i
            while j < n and s[j] == "`":
                j += 1
            run = j - i
            if not in_code:
                in_code = True
                code_ticks = run
            elif run == code_ticks:
                in_code = False
                code_ticks = 0
            buf.append(s[i:j])
            i = j
            continue
        if ch == "|" and not in_code:
            cells.append("".join(buf).strip())
            buf = []
            i += 1
            continue
        buf.append(ch)
        i += 1
    cells.append("".join(buf).strip())
    return cells


def render_markdown_with_toc(md_text: str, current_rel: str) -> tuple[str, list[dict]]:
    """
    将 GFM 风格 Markdown 转换为语义化 HTML 并同步提取去重 TOC 目录树。
    - 彻底消除非标题行首 # 死循环；
    - 支持任意深度有序/无序列表递归嵌套、任务列表与列表内缩进代码块；
    - 支持离线 SVG Mermaid 流程图与 GFM Alert 提示块。
    """
    lines = md_text.splitlines()
    slug_counts: dict[str, int] = {}
    toc: list[dict] = []

    def render_blocks(block_lines: list[str], collect_toc: bool = True) -> str:
        out = []
        i = 0
        n = len(block_lines)

        def parse_list(start_idx: int, base_indent: int) -> tuple[str, int]:
            """递归解析有序/无序嵌套列表，保留序号 start、任务复选框与列表内缩进代码块。"""
            m0 = LIST_ITEM_RE.match(block_lines[start_idx])
            assert m0 is not None
            first_marker = m0.group(2)
            is_ol = first_marker.endswith(".")
            tag = "ol" if is_ol else "ul"
            start_attr = ""
            if is_ol:
                num = int(first_marker[:-1])
                if num != 1:
                    start_attr = f' start="{num}"'

            items_html = []
            k = start_idx
            while k < n:
                if not block_lines[k].strip():
                    # 跳过列表项之间的单个空行，看后续是否仍是同级列表项
                    peek = k + 1
                    while peek < n and not block_lines[peek].strip():
                        peek += 1
                    if peek < n:
                        pm = LIST_ITEM_RE.match(block_lines[peek])
                        if pm and len(pm.group(1)) == base_indent and pm.group(2).endswith(".") == is_ol:
                            k = peek
                            continue
                    break

                lm = LIST_ITEM_RE.match(block_lines[k])
                if not lm:
                    break
                cur_indent = len(lm.group(1))
                cur_is_ol = lm.group(2).endswith(".")
                if cur_indent < base_indent or (cur_indent == base_indent and cur_is_ol != is_ol):
                    break
                if cur_indent > base_indent:
                    break

                item_body = lm.group(3)
                task_match = re.match(r"^\[([ xX])\]\s+(.*)$", item_body)
                li_cls = ""
                if task_match:
                    checked = " checked" if task_match.group(1).lower() == "x" else ""
                    li_cls = ' class="task-item"'
                    first_html = f'<input type="checkbox" disabled{checked}><span>{render_inline(task_match.group(2), current_rel)}</span>'
                else:
                    first_html = render_inline(item_body, current_rel)

                k += 1
                sub_parts = [first_html]

                # 收集隶属于当前列表项的缩进子列表、缩进续行与缩进围栏代码块
                while k < n:
                    nxt = block_lines[k]
                    nxt_s = nxt.strip()
                    if not nxt_s:
                        # 仅当空行之后紧跟更深缩进内容才属于本项
                        peek = k + 1
                        while peek < n and not block_lines[peek].strip():
                            peek += 1
                        if peek < n and (len(block_lines[peek]) - len(block_lines[peek].lstrip(" "))) > base_indent:
                            k = peek
                            continue
                        break

                    nxt_indent = len(nxt) - len(nxt.lstrip(" "))
                    if nxt_indent <= base_indent:
                        break

                    sub_lm = LIST_ITEM_RE.match(nxt)
                    if sub_lm:
                        sub_list_html, k = parse_list(k, len(sub_lm.group(1)))
                        sub_parts.append(sub_list_html)
                        continue

                    if nxt_s.startswith("```"):
                        lang = nxt_s[3:].strip()
                        code_buf = []
                        k += 1
                        while k < n and not block_lines[k].strip().startswith("```"):
                            code_buf.append(block_lines[k])
                            k += 1
                        if k < n:
                            k += 1
                        dedented = textwrap.dedent("\n".join(code_buf))
                        sub_parts.append(_render_code_block(lang, dedented))
                        continue

                    sub_parts.append(f'<div class="li-cont">{render_inline(nxt_s, current_rel)}</div>')
                    k += 1

                items_html.append(f"<li{li_cls}>{''.join(sub_parts)}</li>")

            return f"<{tag}{start_attr}>{''.join(items_html)}</{tag}>", k

        def _render_code_block(lang: str, raw_code: str) -> str:
            if lang.lower() == "mermaid":
                svg_card = render_mermaid_svg(raw_code)
                if svg_card:
                    return svg_card
            lang_label = html.escape(lang or "text")
            code_body = html.escape(raw_code)
            return (
                f'<div class="code-wrap">'
                f'<div class="code-head"><span class="code-lang">{lang_label}</span>'
                f'<button type="button" class="copy-code-btn" data-copy-code>复制</button></div>'
                f'<pre><code>{code_body}</code></pre></div>'
            )

        while i < n:
            prev_i = i
            line = block_lines[i]
            stripped = line.strip()

            if not stripped:
                i += 1
                continue

            # 1) 围栏代码块与 Mermaid 矢量流程图
            if stripped.startswith("```"):
                lang = stripped[3:].strip()
                code_lines = []
                i += 1
                while i < n and not block_lines[i].strip().startswith("```"):
                    code_lines.append(block_lines[i])
                    i += 1
                if i < n:
                    i += 1
                out.append(_render_code_block(lang, "\n".join(code_lines)))
                continue

            # 2) 水平分隔线（支持 --- / *** / ___ 及空格变体，必须放在列表检查之前避免 * * * 误判）
            if HR_RE.match(stripped):
                out.append("<hr>")
                i += 1
                continue

            # 3) 标题
            hm = HEADING_RE.match(stripped)
            if hm:
                lvl = len(hm.group(1))
                title_raw = hm.group(2).strip()
                slug = make_unique_slug(title_raw, slug_counts)
                if collect_toc and 2 <= lvl <= 3:
                    toc.append({"level": lvl, "id": slug, "text": strip_md_syntax(title_raw)})
                out.append(f'<h{lvl} id="{html.escape(slug, quote=True)}">{render_inline(title_raw, current_rel)}</h{lvl}>')
                i += 1
                continue

            # 4) 引用块（递归支持列表/段落与 GFM Alert 提示块）
            if stripped.startswith(">"):
                q_lines = []
                while i < n and block_lines[i].strip().startswith(">"):
                    q_lines.append(re.sub(r"^\s*>\s?", "", block_lines[i]))
                    i += 1
                first_alert = ALERT_RE.match(q_lines[0].strip()) if q_lines else None
                if first_alert:
                    kind = first_alert.group(1).lower()
                    tail = first_alert.group(2).strip()
                    rest = ([tail] if tail else []) + q_lines[1:]
                    inner = render_blocks(rest, collect_toc=False)
                    out.append(
                        f'<div class="alert alert-{kind}">'
                        f'<div class="alert-title">{kind.upper()}</div>{inner}</div>'
                    )
                else:
                    # 若仅含单段多行元信息（如文档顶部强换行摘要），保留紧凑换行；否则递归块级解析
                    has_nested_block = any(
                        LIST_ITEM_RE.match(ql) or ql.strip().startswith(("```", ">")) or HEADING_RE.match(ql.strip())
                        for ql in q_lines
                    )
                    if has_nested_block:
                        out.append(f"<blockquote>{render_blocks(q_lines, collect_toc=False)}</blockquote>")
                    else:
                        inner = "<br>".join(render_inline(ql.rstrip(), current_rel) for ql in q_lines if ql.strip())
                        out.append(f"<blockquote>{inner}</blockquote>")
                continue

            # 5) GFM 表格
            if "|" in stripped and i + 1 < n and _is_table_sep(block_lines[i + 1]):
                headers = _split_table_row(stripped)
                col_count = len(headers)
                aligns = []
                for seg in _split_table_row(block_lines[i + 1]):
                    seg = seg.strip()
                    if seg.startswith(":") and seg.endswith(":"):
                        aligns.append("center")
                    elif seg.endswith(":"):
                        aligns.append("right")
                    else:
                        aligns.append("left")
                i += 2
                rows = []
                while i < n and block_lines[i].strip() and "|" in block_lines[i]:
                    rows.append(_split_table_row(block_lines[i]))
                    i += 1
                thead = "".join(
                    f'<th style="text-align:{aligns[idx] if idx < len(aligns) else "left"}">'
                    f"{render_inline(h, current_rel)}</th>"
                    for idx, h in enumerate(headers)
                )
                tbody_rows = []
                for r in rows:
                    padded = (r + [""] * col_count)[:col_count]
                    tds = "".join(
                        f'<td style="text-align:{aligns[idx] if idx < len(aligns) else "left"}">'
                        f"{render_inline(cell, current_rel)}</td>"
                        for idx, cell in enumerate(padded)
                    )
                    tbody_rows.append(f"<tr>{tds}</tr>")
                out.append(
                    f'<div class="table-wrap"><table><thead><tr>{thead}</tr></thead>'
                    f'<tbody>{"".join(tbody_rows)}</tbody></table></div>'
                )
                continue

            # 6) 嵌套有序/无序与任务列表
            lm0 = LIST_ITEM_RE.match(line)
            if lm0:
                list_html, i = parse_list(i, len(lm0.group(1)))
                out.append(list_html)
                continue

            # 7) 普通段落（严格与上述块级触发条件保持一致，绝不会因行首非标题 # 陷入死循环）
            p_lines = []
            while i < n:
                cur = block_lines[i]
                cs = cur.strip()
                if (
                    not cs
                    or cs.startswith(("```", ">"))
                    or HEADING_RE.match(cs)
                    or HR_RE.match(cs)
                    or LIST_ITEM_RE.match(cur)
                ):
                    break
                if "|" in cs and i + 1 < n and _is_table_sep(block_lines[i + 1]):
                    break
                p_lines.append(cur)
                i += 1

            # 防御性兜底：确保任何边缘输入都不会导致 i 停滞死循环
            if i == prev_i:
                p_lines.append(block_lines[i])
                i += 1

            p_html = "<br>".join(render_inline(pl.rstrip(), current_rel) for pl in p_lines)
            out.append(f"<p>{p_html}</p>")

        return "\n".join(out)

    return render_blocks(lines, collect_toc=True), toc


def render_markdown(md_text: str, current_rel: str) -> str:
    body_html, _ = render_markdown_with_toc(md_text, current_rel)
    return body_html


def render_source_file_html(text: str, rel_posix: str) -> str:
    """将仓库源码/脚本渲染为带行号 id=L{n} 的只读高亮视图，支持 #L16 锚点精准定位。"""
    rows = []
    for idx, line in enumerate(text.splitlines(), start=1):
        rows.append(
            f'<tr id="L{idx}"><td class="ln"><a href="#L{idx}">{idx}</a></td>'
            f'<td class="lc"><code>{html.escape(line)}</code></td></tr>'
        )
    raw_url = "/" + "/".join(urllib.parse.quote(seg) for seg in rel_posix.split("/")) + "?raw=1"
    return (
        f'<div class="src-toolbar"><span>只读源码预览 · 共 {len(rows)} 行</span>'
        f'<a class="src-raw-btn" href="{html.escape(raw_url, quote=True)}">查看纯文本</a></div>'
        f'<div class="src-table-wrap"><table class="src-table"><tbody>{"".join(rows)}</tbody></table></div>'
    )


PAGE_TEMPLATE = """<!doctype html>
<html lang="zh-Hans">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>{page_title} · SAO 项目全景 Wiki</title>
<style>
:root {{
  --bg-top: #dcecf9;
  --bg-bottom: #f3f8fc;
  --glass: rgba(255, 255, 255, 0.80);
  --glass-strong: rgba(255, 255, 255, 0.92);
  --panel: rgba(255, 255, 255, 0.72);
  --border: rgba(24, 66, 102, 0.14);
  --border-strong: rgba(24, 66, 102, 0.24);
  --text: #162a3d;
  --muted: #526d82;
  --accent: #166fa8;
  --accent-soft: rgba(22, 111, 168, 0.11);
  --gold: #8c5a10;
  --code-bg: #eef4fa;
  --code-ink: #173a57;
  --pre-bg: #f6f9fc;
  --mm-card: rgba(255, 255, 255, 0.94);
  --mm-border: rgba(24, 66, 102, 0.22);
  --mm-edge: #357eb3;
  --shadow: 0 10px 28px rgba(20, 56, 88, 0.08);
}}
html[data-theme="dark"] {{
  --bg-top: #101b29;
  --bg-bottom: #0b1119;
  --glass: rgba(16, 25, 36, 0.88);
  --glass-strong: rgba(20, 31, 45, 0.94);
  --panel: rgba(20, 30, 42, 0.78);
  --border: rgba(154, 206, 232, 0.16);
  --border-strong: rgba(154, 206, 232, 0.28);
  --text: #e8f1f8;
  --muted: #93acc0;
  --accent: #67d8ff;
  --accent-soft: rgba(103, 216, 255, 0.14);
  --gold: #ffd479;
  --code-bg: rgba(148, 198, 232, 0.13);
  --code-ink: #bfeaff;
  --pre-bg: #0a1017;
  --mm-card: rgba(19, 30, 43, 0.92);
  --mm-border: rgba(154, 206, 232, 0.26);
  --mm-edge: #67d8ff;
  --shadow: 0 12px 32px rgba(0, 0, 0, 0.36);
}}
* {{ box-sizing: border-box; }}
body {{
  margin: 0;
  font-family: -apple-system, BlinkMacSystemFont, "PingFang SC", "SF Pro Text", "Helvetica Neue", sans-serif;
  background: linear-gradient(180deg, var(--bg-top) 0%, var(--bg-bottom) 38%, var(--bg-bottom) 100%);
  background-attachment: fixed;
  color: var(--text);
  line-height: 1.72;
  display: flex;
  min-height: 100vh;
}}
:focus-visible {{
  outline: 2px solid var(--accent);
  outline-offset: 2px;
  border-radius: 6px;
}}
aside.sidebar {{
  width: 272px;
  flex-shrink: 0;
  background: var(--glass);
  border-right: 1px solid var(--border);
  padding: 20px 16px;
  position: sticky;
  top: 0;
  height: 100vh;
  overflow-y: auto;
  backdrop-filter: blur(20px) saturate(150%);
  -webkit-backdrop-filter: blur(20px) saturate(150%);
  display: flex;
  flex-direction: column;
}}
.brand {{
  padding: 2px 6px 14px;
  border-bottom: 1px solid var(--border);
  margin-bottom: 14px;
}}
.brand-row {{
  display: flex;
  align-items: center;
  justify-content: space-between;
  gap: 8px;
}}
.brand h1 {{
  margin: 0;
  font-size: 16.5px;
  letter-spacing: 0.2px;
  color: var(--text);
}}
.theme-toggle {{
  border: 1px solid var(--border);
  background: var(--glass-strong);
  color: var(--text);
  border-radius: 8px;
  padding: 5px 8px;
  font-size: 12px;
  cursor: pointer;
  display: inline-flex;
  align-items: center;
  gap: 5px;
  flex-shrink: 0;
}}
.theme-toggle svg {{ width: 14px; height: 14px; }}
.brand .meta-pills {{
  margin-top: 8px;
  display: flex;
  flex-wrap: wrap;
  gap: 5px;
}}
.meta-pill {{
  display: inline-block;
  padding: 2px 7px;
  border-radius: 6px;
  background: var(--accent-soft);
  border: 1px solid var(--border);
  color: var(--accent);
  font-family: ui-monospace, SFMono-Regular, Menlo, monospace;
  font-size: 11px;
  font-weight: 600;
}}
.brand .meta-time {{
  margin-top: 6px;
  font-size: 11.5px;
  color: var(--muted);
}}
.back-3d-btn {{
  display: flex;
  align-items: center;
  justify-content: center;
  gap: 8px;
  padding: 10px 12px;
  margin-bottom: 12px;
  border-radius: 10px;
  background: var(--accent);
  color: #ffffff;
  text-decoration: none;
  font-size: 13.5px;
  font-weight: 600;
  box-shadow: 0 6px 16px rgba(22, 111, 168, 0.24);
  transition: transform 0.15s ease, filter 0.15s ease;
}}
.back-3d-btn:hover {{ filter: brightness(1.07); transform: translateY(-1px); }}
.back-3d-btn svg {{ width: 16px; height: 16px; flex-shrink: 0; }}
[hidden] {{ display: none !important; }}
#match-count:not(:empty) {{ padding: 0 16px 8px; font-size: 13px; }}
.nav-search {{
  position: relative;
  margin-bottom: 10px;
}}
.nav-search svg {{
  position: absolute;
  left: 10px;
  top: 50%;
  transform: translateY(-50%);
  width: 14px;
  height: 14px;
  color: var(--muted);
  pointer-events: none;
}}
.nav-search input {{
  width: 100%;
  padding: 7px 10px 7px 30px;
  border-radius: 8px;
  border: 1px solid var(--border);
  background: var(--glass-strong);
  color: var(--text);
  font-size: 12.5px;
}}
nav.doc-nav a {{
  display: flex;
  align-items: center;
  gap: 9px;
  padding: 9px 11px;
  margin-bottom: 4px;
  border-radius: 9px;
  color: var(--text);
  text-decoration: none;
  font-size: 13.5px;
  border-left: 3px solid transparent;
  transition: background 0.14s ease, color 0.14s ease;
}}
nav.doc-nav a svg {{ width: 15px; height: 15px; color: var(--muted); flex-shrink: 0; }}
nav.doc-nav a:hover {{ background: var(--accent-soft); }}
nav.doc-nav a.active {{
  background: var(--accent-soft);
  color: var(--accent);
  font-weight: 600;
  border-left-color: var(--accent);
}}
nav.doc-nav a.active svg {{ color: var(--accent); }}
.side-foot {{
  margin-top: auto;
  padding: 12px 6px 0;
  border-top: 1px solid var(--border);
  font-size: 11.5px;
  color: var(--muted);
}}
.content-shell {{
  flex: 1;
  min-width: 0;
  display: flex;
  justify-content: center;
  gap: 28px;
  padding: 28px 34px 72px;
}}
main {{
  flex: 1;
  min-width: 0;
  max-width: 960px;
  background: var(--glass-strong);
  border: 1px solid var(--border);
  border-radius: 18px;
  padding: 32px 40px 54px;
  box-shadow: var(--shadow);
  backdrop-filter: blur(16px);
}}
.crumb-row {{
  display: flex;
  align-items: center;
  justify-content: space-between;
  gap: 12px;
  flex-wrap: wrap;
  margin-bottom: 16px;
  padding-bottom: 12px;
  border-bottom: 1px solid var(--border);
}}
.crumb {{
  font-size: 12px;
  color: var(--muted);
}}
.crumb-3d-link {{
  display: inline-flex;
  align-items: center;
  gap: 6px;
  font-size: 12px;
  font-weight: 600;
  color: var(--accent);
  text-decoration: none;
  padding: 4px 10px;
  border-radius: 999px;
  background: var(--accent-soft);
  border: 1px solid var(--border);
}}
.crumb-3d-link:hover {{ filter: brightness(0.95); }}
aside.toc-rail {{
  width: 224px;
  flex-shrink: 0;
  position: sticky;
  top: 24px;
  align-self: flex-start;
  max-height: calc(100vh - 48px);
  overflow-y: auto;
  background: var(--glass);
  border: 1px solid var(--border);
  border-radius: 14px;
  padding: 14px 14px 16px;
  backdrop-filter: blur(16px);
}}
.toc-title {{
  font-size: 11.5px;
  font-weight: 700;
  letter-spacing: 0.4px;
  text-transform: uppercase;
  color: var(--muted);
  margin-bottom: 10px;
}}
.toc-rail a {{
  display: -webkit-box;
  -webkit-line-clamp: 2;
  -webkit-box-orient: vertical;
  overflow: hidden;
  font-size: 12.2px;
  line-height: 1.45;
  padding: 0 8px;
  margin: 6px 0;
  color: var(--muted);
  text-decoration: none;
  border-left: 2px solid transparent;
  border-radius: 0 6px 6px 0;
}}
.toc-rail a.lvl-3 {{ padding-left: 18px; font-size: 12px; }}
.toc-rail a:hover {{ color: var(--text); background: var(--accent-soft); }}
.toc-rail a.active {{ color: var(--accent); font-weight: 600; border-left-color: var(--accent); background: var(--accent-soft); }}
article h1 {{ font-size: 27px; margin: 0 0 18px; color: var(--text); line-height: 1.3; }}
article h2 {{
  font-size: 19.5px;
  margin: 30px 0 14px;
  padding-bottom: 7px;
  border-bottom: 1px solid var(--border);
  color: var(--text);
  scroll-margin-top: 20px;
}}
article h3 {{ font-size: 16px; margin: 22px 0 10px; color: var(--gold); scroll-margin-top: 20px; }}
article h4 {{ font-size: 14.5px; margin: 16px 0 8px; color: var(--accent); }}
article p {{ margin: 10px 0 14px; }}
article a {{ color: var(--accent); text-decoration: none; font-weight: 500; }}
article a:hover {{ text-decoration: underline; }}
article blockquote {{
  margin: 14px 0 18px;
  padding: 12px 16px;
  background: var(--accent-soft);
  border-left: 3px solid var(--accent);
  border-radius: 0 10px 10px 0;
  color: var(--text);
  font-size: 13.5px;
}}
.alert {{
  margin: 14px 0 18px;
  padding: 12px 16px;
  border-radius: 10px;
  border: 1px solid var(--border);
  border-left: 4px solid var(--accent);
  background: var(--accent-soft);
  font-size: 13.5px;
}}
.alert-warning, .alert-caution {{ border-left-color: #c9353b; background: rgba(201, 53, 59, 0.08); }}
.alert-title {{ font-size: 11px; font-weight: 700; letter-spacing: 0.5px; margin-bottom: 4px; color: var(--accent); }}
.alert-warning .alert-title, .alert-caution .alert-title {{ color: #c9353b; }}
article code {{
  background: var(--code-bg);
  padding: 1.5px 5.5px;
  border-radius: 5px;
  font-family: ui-monospace, SFMono-Regular, Menlo, Monaco, monospace;
  font-size: 12.5px;
  color: var(--code-ink);
}}
.code-wrap {{
  margin: 14px 0 18px;
  background: var(--pre-bg);
  border: 1px solid var(--border);
  border-radius: 11px;
  overflow: hidden;
}}
.code-head {{
  display: flex;
  align-items: center;
  justify-content: space-between;
  padding: 6px 12px;
  background: var(--accent-soft);
  border-bottom: 1px solid var(--border);
}}
.code-lang {{
  font-size: 11px;
  font-weight: 600;
  color: var(--muted);
  text-transform: uppercase;
}}
.copy-code-btn {{
  border: 1px solid var(--border);
  background: var(--glass-strong);
  color: var(--text);
  border-radius: 6px;
  padding: 2px 9px;
  font-size: 11.5px;
  cursor: pointer;
}}
.copy-code-btn:hover {{ border-color: var(--accent); color: var(--accent); }}
.code-wrap pre {{
  margin: 0;
  padding: 14px 16px;
  overflow-x: auto;
  font-size: 12.8px;
  line-height: 1.58;
}}
.code-wrap pre code {{ background: none; padding: 0; color: var(--text); }}
.mermaid-card {{
  margin: 18px 0 22px;
  border: 1px solid var(--border);
  border-radius: 14px;
  background: var(--panel);
  overflow: hidden;
}}
.mermaid-head {{
  display: flex;
  align-items: center;
  justify-content: space-between;
  padding: 8px 14px;
  border-bottom: 1px solid var(--border);
  background: var(--accent-soft);
  gap: 10px;
}}
.mermaid-badge {{ font-size: 11.5px; font-weight: 700; color: var(--accent); }}
.mermaid-src summary {{ font-size: 11.5px; color: var(--muted); cursor: pointer; user-select: none; }}
.mermaid-src pre {{
  margin: 8px 0 0;
  padding: 10px;
  background: var(--pre-bg);
  border-radius: 8px;
  font-size: 11.5px;
  max-width: 680px;
  overflow-x: auto;
}}
.mermaid-canvas {{
  padding: 12px;
  overflow-x: auto;
  text-align: center;
}}
.mermaid-svg {{ max-width: 100%; height: auto; display: block; margin: 0 auto; }}
.table-wrap {{
  width: 100%;
  overflow-x: auto;
  margin: 14px 0 22px;
  border: 1px solid var(--border);
  border-radius: 12px;
  background: var(--panel);
}}
table {{ width: 100%; border-collapse: collapse; font-size: 13.5px; }}
th, td {{
  padding: 10px 12px;
  border-bottom: 1px solid var(--border);
  vertical-align: top;
}}
td:first-child {{ min-width: 176px; word-break: keep-all; }}
td:last-child {{ min-width: 126px; }}
th {{
  background: var(--accent-soft);
  color: var(--text);
  font-weight: 700;
  white-space: nowrap;
}}
tr:last-child td {{ border-bottom: none; }}
tr:hover td {{ background: rgba(22, 111, 168, 0.04); }}
article img {{
  max-width: 100%;
  height: auto;
  border-radius: 10px;
  border: 1px solid var(--border);
  box-shadow: 0 8px 22px rgba(18, 48, 76, 0.14);
  cursor: zoom-in;
  display: block;
  margin: 6px auto;
}}
td img {{ max-height: 340px; object-fit: contain; }}
ul, ol {{ padding-left: 22px; margin: 8px 0 14px; }}
li {{ margin: 5px 0; }}
li.task-item {{ list-style: none; margin-left: -18px; display: flex; align-items: baseline; gap: 7px; }}
.li-cont {{ margin-top: 4px; color: var(--muted); }}
hr {{ border: none; border-top: 1px solid var(--border); margin: 26px 0; }}
.src-toolbar {{
  display: flex;
  align-items: center;
  justify-content: space-between;
  margin-bottom: 12px;
  font-size: 12.5px;
  color: var(--muted);
}}
.src-raw-btn {{
  padding: 4px 10px;
  border-radius: 7px;
  border: 1px solid var(--border);
  background: var(--accent-soft);
  color: var(--accent);
  font-size: 12px;
}}
.src-table-wrap {{
  border: 1px solid var(--border);
  border-radius: 10px;
  overflow-x: auto;
  background: var(--pre-bg);
}}
.src-table {{ width: 100%; border-collapse: collapse; font-family: ui-monospace, SFMono-Regular, Menlo, monospace; font-size: 12.5px; line-height: 1.55; }}
.src-table td {{ padding: 1px 10px; border: none; }}
.src-table td.ln {{ width: 52px; text-align: right; color: var(--muted); user-select: none; border-right: 1px solid var(--border); }}
.src-table td.ln a {{ color: inherit; text-decoration: none; }}
.src-table td.lc code {{ background: none; padding: 0; white-space: pre; color: var(--text); }}
.src-table tr:target td {{ background: rgba(255, 200, 64, 0.28); }}
#lightbox {{
  position: fixed; inset: 0; z-index: 9999;
  background: rgba(12, 22, 34, 0.86);
  display: none; align-items: center; justify-content: center;
  padding: 28px; cursor: zoom-out;
  backdrop-filter: blur(10px);
}}
#lightbox.open {{ display: flex; }}
#lightbox img {{
  max-width: 96vw; max-height: 92vh;
  border-radius: 12px;
  box-shadow: 0 18px 60px rgba(0, 0, 0, 0.55);
}}
@media (max-width: 1220px) {{
  aside.toc-rail {{ display: none; }}
}}
@media (max-width: 900px) {{
  body {{ flex-direction: column; }}
  aside.sidebar {{ width: 100%; height: auto; position: static; }}
  .content-shell {{ padding: 14px; }}
  main {{ padding: 20px 18px 40px; }}
}}
</style>
<script>
(function(){{
  const saved = localStorage.getItem('sao_wiki_theme');
  if (saved === 'dark') document.documentElement.setAttribute('data-theme', 'dark');
}})();
</script>
</head>
<body>
<aside class="sidebar">
  <div class="brand">
    <div class="brand-row">
      <h1>SAO · 全景 Wiki</h1>
      <button type="button" class="theme-toggle" id="btn-theme" title="切换日间晴空 / 暗夜阅读主题">{sun_icon}<span>主题</span></button>
    </div>
    <div class="meta-pills">
      {baseline_pills_html}
    </div>
    <div class="meta-time">核实：{updated_at_html}</div>
  </div>
  <a class="back-3d-btn" href="{back_3d_href}">{cube_icon}<span>返回 3D 空间沙盘</span></a>
  <div class="nav-search">
    {search_icon}
    <input type="search" id="nav-filter" placeholder="筛选导航、章节和知识库条目…" aria-label="筛选文档导航">
  </div>
  <output id="match-count" aria-live="polite"></output>
  <nav class="doc-nav" id="doc-nav">
    {nav_html}
  </nav>
  <div class="side-foot">
    点击任意截图可放大查看原图。<br>
    目录与正文取自项目文件。
  </div>
</aside>
<div class="content-shell">
  <main>
    <div class="crumb-row">
      <div class="crumb">当前文件：<code>{current_rel}</code></div>
      <a class="crumb-3d-link" href="{back_3d_href}">在 3D 空间中聚焦相关节点 ↗</a>
    </div>
    <article data-index="{current_rel}">{body_html}</article>
  </main>
  {toc_html}
</div>
<div id="lightbox" role="dialog" aria-modal="true" aria-label="图片放大预览" title="点击任意处或按 Esc 关闭"><img id="lightbox-img" src="" alt=""></div>
<script>
const lb = document.getElementById('lightbox');
const lbImg = document.getElementById('lightbox-img');
document.querySelectorAll('[data-lightbox]').forEach(el => {{
  el.addEventListener('click', e => {{
    e.preventDefault();
    lbImg.src = el.getAttribute('data-lightbox');
    lb.classList.add('open');
  }});
}});
lb.addEventListener('click', () => lb.classList.remove('open'));
document.addEventListener('keydown', e => {{ if (e.key === 'Escape') lb.classList.remove('open'); }});

// 昼/夜主题切换（默认与 3D 沙盘统一的晴空浅色玻璃）
document.getElementById('btn-theme')?.addEventListener('click', () => {{
  const root = document.documentElement;
  const isDark = root.getAttribute('data-theme') === 'dark';
  if (isDark) {{
    root.removeAttribute('data-theme');
    localStorage.setItem('sao_wiki_theme', 'light');
  }} else {{
    root.setAttribute('data-theme', 'dark');
    localStorage.setItem('sao_wiki_theme', 'dark');
  }}
}});

// 左侧导航与 TOC 快速筛选
document.getElementById('nav-filter')?.addEventListener('input', e => {{
  const q = e.target.value.trim().toLowerCase();
  const index = document.querySelector('article[data-index="docs/wiki/知识库.md"]');
  if (index) {{
    index.querySelectorAll('li, tbody tr').forEach(row => {{
      const heading = row.closest('ul,.table-wrap')?.previousElementSibling;
      const group = heading?.matches('h2,h3') ? heading.textContent : '';
      const paths = Array.from(row.querySelectorAll('a[href]'), a => decodeURI(a.pathname)).join(' ');
      row.hidden = !!q && !(group + ' ' + row.textContent + ' ' + paths).toLowerCase().includes(q);
    }});
    const count = index.querySelectorAll('li:not([hidden]), tbody tr:not([hidden])').length;
    const matches = document.getElementById('match-count');
    matches.textContent = q ? (count ? '匹配 ' + count + ' 项' : '没有匹配项，试试角色、光影或清理') : '';
    index.querySelectorAll('ul,.table-wrap').forEach(block => {{
      const heading = block.previousElementSibling;
      block.hidden = !!q && !block.querySelector('li:not([hidden]), tbody tr:not([hidden])');
      if (heading?.matches('h3')) heading.hidden = block.hidden;
    }});
  }}
  document.querySelectorAll('#doc-nav a').forEach(a => {{
    a.style.display = !q || a.textContent.toLowerCase().includes(q) ? 'flex' : 'none';
  }});
  document.querySelectorAll('#toc-rail a').forEach(a => {{
    a.style.display = !q || a.textContent.toLowerCase().includes(q) ? 'block' : 'none';
  }});
}});

// 代码块一键复制
document.querySelectorAll('[data-copy-code]').forEach(btn => {{
  btn.addEventListener('click', async () => {{
    const code = btn.closest('.code-wrap')?.querySelector('pre code')?.textContent || '';
    try {{
      await navigator.clipboard.writeText(code);
      btn.textContent = '已复制';
      setTimeout(() => btn.textContent = '复制', 1600);
    }} catch {{
      btn.textContent = '复制失败';
    }}
  }});
}});

// 右侧 TOC 滚动定位联动
const tocLinks = Array.from(document.querySelectorAll('#toc-rail a'));
if (tocLinks.length) {{
  tocLinks[0].classList.add('active');
}}
if (tocLinks.length && 'IntersectionObserver' in window) {{
  const targets = tocLinks.map(a => document.getElementById(decodeURIComponent(a.getAttribute('href').slice(1)))).filter(Boolean);
  const obs = new IntersectionObserver(entries => {{
    for (const ent of entries) {{
      if (ent.isIntersecting) {{
        const id = ent.target.id;
        tocLinks.forEach(a => a.classList.toggle('active', decodeURIComponent(a.getAttribute('href').slice(1)) === id));
      }}
    }}
  }}, {{ rootMargin: '-12% 0px -75% 0px', threshold: 0.01 }});
  targets.forEach(t => obs.observe(t));
  // 页面滚动到底部时强制高亮最后一个章节，防止底部短章节无法触发顶区相交
  window.addEventListener('scroll', () => {{
    if (window.innerHeight + window.scrollY >= document.documentElement.scrollHeight - 24 && tocLinks.length) {{
      tocLinks.forEach((a, i) => a.classList.toggle('active', i === tocLinks.length - 1));
    }}
  }}, {{ passive: true }});
}}
</script>
</body>
</html>
"""


def probe_local_port(port: int, timeout: float = 0.25) -> bool:
    """探测本机指定端口是否在线，供 3D Wiki 的 GM 指挥枢纽实时显示状态。"""
    try:
        with socket.create_connection(("127.0.0.1", port), timeout=timeout):
            return True
    except OSError:
        return False


def _safe_env_port(name: str, default: int) -> int:
    try:
        v = int(os.environ.get(name, str(default)) or default)
        return v if 1 <= v <= 65535 else default
    except ValueError:
        return default


def probe_all_gm_ports(fresh: bool = False) -> dict:
    """并发探测全部已知本地工具端口（含短 TTL 缓存），避免串行阻塞抽屉打开。"""
    now = time.monotonic()
    with _GM_CACHE_LOCK:
        if not fresh and _GM_CACHE["data"] and (now - _GM_CACHE["ts"]) < 1.5:
            return _GM_CACHE["data"]

    room_port = _safe_env_port("AINCRAD_ROOM_PORT", 46186)
    ports = [46183, room_port]

    results = {}
    with concurrent.futures.ThreadPoolExecutor(max_workers=len(ports)) as pool:
        futs = {pool.submit(probe_local_port, pt): pt for pt in ports}
        for fut, pt in futs.items():
            try:
                results[str(pt)] = bool(fut.result())
            except Exception:
                results[str(pt)] = False

    payload = {
        **results,
        "ports": {"scaleGm": 46183, "room": room_port},
        "checkedAt": datetime.datetime.now().astimezone().strftime("%H:%M:%S"),
    }
    with _GM_CACHE_LOCK:
        _GM_CACHE["ts"] = now
        _GM_CACHE["data"] = payload
    return payload


class WikiHandler(http.server.BaseHTTPRequestHandler):
    protocol_version = "HTTP/1.1"

    def log_message(self, format: str, *args) -> None:
        # 过滤 2xx/3xx 静态资源噪音，但严格保留 4xx/5xx 异常与写盘审计日志供排障
        msg = format % args
        if any(code in msg for code in (" 4", " 5", "AUDIT", "WARN", "ERROR")):
            ts = datetime.datetime.now().astimezone().strftime("%Y-%m-%d %H:%M:%S")
            sys.stderr.write(f"[{ts}] {self.address_string()} {msg}\n")
            sys.stderr.flush()

    def _is_allowed_host(self) -> bool:
        """校验 Host 头防止 DNS Rebinding 跨站访问本机服务。"""
        host = (self.headers.get("Host") or "").strip().lower()
        if not host:
            return True
        if ALLOW_REMOTE_WRITES:
            return True
        # 剥离端口号
        if host.startswith("["):
            host_only = host.split("]")[0] + "]"
        else:
            host_only = host.split(":")[0]
        return host_only in ("127.0.0.1", "localhost", "[::1]")

    def _is_same_local_origin(self) -> bool:
        """校验 POST 请求的 Origin/Referer/Sec-Fetch-Site，阻止外部网页静默 CSRF 篡改仓库文件。"""
        sec_site = (self.headers.get("Sec-Fetch-Site") or "").strip().lower()
        if sec_site and sec_site not in ("same-origin", "none"):
            return False
        for hdr in ("Origin", "Referer"):
            val = (self.headers.get(hdr) or "").strip()
            if not val:
                continue
            p = urllib.parse.urlsplit(val)
            if p.scheme != "http" or (p.hostname or "").lower() not in ("127.0.0.1", "localhost", "::1"):
                return False
            if (p.port or 80) != self.server.server_port:
                return False
        return True

    def _safe_write(self, data: bytes) -> None:
        try:
            self.wfile.write(data)
        except (BrokenPipeError, ConnectionResetError):
            pass

    def _send_json(self, payload: object, status: int = 200, head_only: bool = False) -> None:
        raw = json.dumps(payload, ensure_ascii=False).encode("utf-8")
        self.send_response(status)
        self.send_header("Content-Type", "application/json; charset=utf-8")
        self.send_header("Cache-Control", "no-store")
        self.send_header("X-Content-Type-Options", "nosniff")
        self.send_header("Content-Length", str(len(raw)))
        self.end_headers()
        if not head_only:
            self._safe_write(raw)

    def _send_html(self, html_str: str, status: int = 200, head_only: bool = False) -> None:
        raw = html_str.encode("utf-8")
        self.send_response(status)
        self.send_header("Content-Type", "text/html; charset=utf-8")
        self.send_header("Cache-Control", "no-cache")
        self.send_header("X-Content-Type-Options", "nosniff")
        self.send_header("Content-Length", str(len(raw)))
        self.end_headers()
        if not head_only:
            self._safe_write(raw)

    def _render_doc_page(self, page_title: str, rel_posix: str, body_html: str, toc: list[dict]) -> str:
        meta = get_spatial_meta()
        back_3d_href = "/#tower"
        nav_parts = []
        for fname, label, icon_key, deep_href in NAV_ITEMS:
            is_cur = rel_posix == f"docs/wiki/{fname}"
            if is_cur:
                back_3d_href = deep_href
            active = "active" if is_cur else ""
            href = "/docs/wiki/" + urllib.parse.quote(fname)
            icon_svg = SVG_ICONS.get(icon_key, "")
            nav_parts.append(f'<a class="{active}" href="{href}">{icon_svg}<span>{html.escape(label)}</span></a>')

        toc_html = ""
        if toc:
            links = "".join(
                f'<a class="lvl-{item["level"]}" href="#{html.escape(item["id"], quote=True)}">'
                f'{html.escape(item["text"])}</a>'
                for item in toc
            )
            toc_html = f'<aside class="toc-rail" id="toc-rail" aria-label="本页目录"><div class="toc-title">本页目录</div>{links}</aside>'

        # 拆分版本基线为两枚清爽短徽章，杜绝侧栏窄宽下把 (+ 12-28 WIP) 硬拆断行
        parts = [seg.strip() for seg in meta["baseline"].split("/") if seg.strip()]
        baseline_pills = "".join(f'<span class="meta-pill">{html.escape(seg)}</span>' for seg in (parts or [meta["baseline"]]))

        return PAGE_TEMPLATE.format(
            page_title=html.escape(page_title),
            sun_icon=SVG_ICONS["sun"],
            cube_icon=SVG_ICONS["cube"],
            search_icon=SVG_ICONS["search"],
            baseline_pills_html=baseline_pills,
            updated_at_html=html.escape(meta["updatedAt"] or "实时读取"),
            back_3d_href=html.escape(back_3d_href, quote=True),
            nav_html="".join(nav_parts),
            current_rel=html.escape(rel_posix),
            body_html=body_html,
            toc_html=toc_html,
        )

    def do_OPTIONS(self) -> None:
        self.send_response(204)
        self.send_header("Allow", "GET, HEAD, POST, OPTIONS")
        self.send_header("Content-Length", "0")
        self.end_headers()

    def do_HEAD(self) -> None:
        self._handle_get(head_only=True)

    def do_GET(self) -> None:
        self._handle_get(head_only=False)

    def do_POST(self) -> None:
        if not self._is_allowed_host():
            self._send_json({"ok": False, "error": "拒绝非本机 Host 访问"}, 403)
            return
        parsed = urllib.parse.urlparse(self.path)
        if parsed.path != "/api/spatial/civilization":
            self._send_json({"ok": False, "error": "未知 API 路径"}, 404)
            return
        if not self._is_same_local_origin():
            self._send_json({"ok": False, "error": "拒绝跨站写入请求"}, 403)
            return
        ctype = (self.headers.get("Content-Type") or "").split(";")[0].strip().lower()
        if ctype != "application/json":
            self._send_json({"ok": False, "error": "仅接受 application/json 请求"}, 415)
            return

        try:
            length = int(self.headers.get("Content-Length", "0"))
            if length <= 0 or length > 256 * 1024:
                self._send_json({"ok": False, "error": "无效请求体大小"}, 400)
                return
            body = json.loads(self.rfile.read(length).decode("utf-8"))
        except Exception as exc:
            self._send_json({"ok": False, "error": f"JSON 解析失败: {exc}"}, 400)
            return

        if not isinstance(body, dict):
            self._send_json({"ok": False, "error": "请求体必须为 JSON 对象"}, 400)
            return

        civ_id = str(body.get("id", "")).strip()
        if not civ_id:
            self._send_json({"ok": False, "error": "缺少文明 ID"}, 400)
            return

        # 严格校验全部白名单字段类型、长度、必填与颜色/状态枚举，阻止持久型 CSS 注入与空标题污染
        cleaned_patch: dict[str, str] = {}
        for key, max_len in CIV_FIELD_MAX_LEN.items():
            if key not in body:
                continue
            val = body[key]
            if not isinstance(val, str):
                self._send_json({"ok": False, "error": f"字段 {key} 必须为字符串"}, 400)
                return
            sval = val.strip()
            if len(sval) > max_len:
                self._send_json({"ok": False, "error": f"字段 {key} 超过最大长度 {max_len}"}, 400)
                return
            if key == "name" and not sval:
                self._send_json({"ok": False, "error": "文明名称不能为空"}, 400)
                return
            if key in ("color", "accentColor", "rimColor") and not HEX_COLOR_RE.match(sval):
                self._send_json({"ok": False, "error": f"颜色字段 {key} 必须为 #RRGGBB 格式"}, 400)
                return
            if key == "status" and sval not in ALLOWED_CIV_STATUS:
                self._send_json({"ok": False, "error": f"无效状态枚举 {sval}"}, 400)
                return
            cleaned_patch[key] = sval

        tmp_path = None
        try:
            with SPATIAL_LOCK:
                data = json.loads(SPATIAL_JSON.read_text(encoding="utf-8"))
                updated = None
                for civ in data.get("tower", {}).get("civilizations", []):
                    if civ.get("id") == civ_id:
                        civ.update(cleaned_patch)
                        updated = dict(civ)
                        break
                if updated is None:
                    self._send_json({"ok": False, "error": f"未找到文明 {civ_id}"}, 404)
                    return

                now_dt = datetime.datetime.now().astimezone()
                offset_raw = now_dt.strftime("%z")
                offset_fmt = f"{offset_raw[:3]}:{offset_raw[3:]}" if len(offset_raw) == 5 else "+08:00"
                now_str = f"{now_dt.strftime('%Y-%m-%d %H:%M')} ({offset_fmt})"
                data.setdefault("meta", {})["updatedAt"] = now_str

                # 使用进程内唯一临时文件 + fsync + os.replace，避免多线程共用固定 .json.tmp 写坏数据
                fd, tmp_name = tempfile.mkstemp(dir=str(SPATIAL_JSON.parent), prefix=".spatial_data.", suffix=".tmp")
                tmp_path = pathlib.Path(tmp_name)
                with os.fdopen(fd, "w", encoding="utf-8") as fh:
                    fh.write(json.dumps(data, ensure_ascii=False, indent=2) + "\n")
                    fh.flush()
                    os.fsync(fh.fileno())
                os.chmod(tmp_path, 0o644)
                os.replace(tmp_path, SPATIAL_JSON)
                tmp_path = None

            self.log_message("AUDIT POST /api/spatial/civilization id=%s", civ_id)
            self._send_json({"ok": True, "civilization": updated, "updatedAt": now_str})
        except Exception as exc:
            self._send_json({"ok": False, "error": f"保存失败: {exc}"}, 500)
        finally:
            if tmp_path and tmp_path.exists():
                try:
                    tmp_path.unlink()
                except OSError:
                    pass

    def _handle_get(self, head_only: bool = False) -> None:
        if not self._is_allowed_host():
            self._send_json({"error": "Forbidden host"}, 403, head_only=head_only)
            return

        parsed = urllib.parse.urlparse(self.path)
        clean_path = urllib.parse.unquote(parsed.path)
        qs = urllib.parse.parse_qs(parsed.query)

        # 1) 服务身份与代码指纹 API（供 打开Wiki.command 识别端口归属与代码更新热重启）
        if clean_path == "/api/identity":
            self._send_json(
                {
                    "project": "sao-wiki",
                    "root": str(REPO_ROOT),
                    "pid": os.getpid(),
                    "scriptHash": SCRIPT_HASH,
                    "port": self.server.server_port,
                },
                head_only=head_only,
            )
            return

        # 2) 空间数据 API（加锁读取，不缓存）
        if clean_path == "/api/spatial":
            try:
                with SPATIAL_LOCK:
                    if not SPATIAL_JSON.is_file():
                        self._send_json({"error": "spatial_data.json missing"}, 404, head_only=head_only)
                        return
                    data = json.loads(SPATIAL_JSON.read_text(encoding="utf-8"))
                self._send_json(data, head_only=head_only)
            except Exception as exc:
                self._send_json({"error": f"读取 spatial_data.json 失败: {exc}"}, 500, head_only=head_only)
            return

        # 3) 本地 GM 并发探活 API
        if clean_path == "/api/gm-status":
            fresh = (qs.get("fresh") or [""])[0] in ("1", "true")
            self._send_json(probe_all_gm_ports(fresh=fresh), head_only=head_only)
            return

        # 4) 按需内嵌 Markdown 规范预览 API
        if clean_path == "/api/doc-preview":
            raw_doc = (qs.get("path") or [""])[0]
            target, rel_posix, code = resolve_safe_repo_file(raw_doc, allow_wiki_shorthand=False)
            if code != 200 or target is None or rel_posix is None:
                self._send_json({"error": f"无法访问文档 ({code})"}, code, head_only=head_only)
                return
            if target.suffix.lower() != ".md":
                self._send_json({"error": "仅支持预览 Markdown 文档"}, 400, head_only=head_only)
                return
            if target.stat().st_size > 4 * 1024 * 1024:
                self._send_json({"error": "文档过大，不支持弹窗预览"}, 413, head_only=head_only)
                return
            md_text = target.read_text(encoding="utf-8", errors="replace")
            page_title = extract_first_h1(md_text, target.stem)
            body_html, toc = render_markdown_with_toc(md_text, rel_posix)
            self._send_json(
                {
                    "title": page_title,
                    "path": rel_posix,
                    "url": "/" + "/".join(urllib.parse.quote(seg) for seg in rel_posix.split("/")),
                    "html": body_html,
                    "toc": toc,
                },
                head_only=head_only,
            )
            return

        # 5) 根路径与 /3d 默认进入 3D 空间立体 Wiki
        req_path = clean_path.lstrip("/")
        if not req_path or req_path in ("3d", "3d/", "docs/wiki", "docs/wiki/"):
            req_path = "docs/wiki/spatial.html"

        target, rel_posix, code = resolve_safe_repo_file(req_path, allow_wiki_shorthand=True)
        if code != 200 or target is None or rel_posix is None:
            self.send_error(code, "Forbidden" if code == 403 else f"Not found: {rel_posix or req_path}")
            return

        ext = target.suffix.lower()

        # 5a) Markdown 实时渲染页
        if ext == ".md":
            md_text = target.read_text(encoding="utf-8", errors="replace")
            page_title = extract_first_h1(md_text, target.stem)
            body_html, toc = render_markdown_with_toc(md_text, rel_posix)
            page = self._render_doc_page(page_title, rel_posix, body_html, toc)
            self._send_html(page, head_only=head_only)
            return

        # 5b) 仓库源码与脚本只读行号视图（避免 .inl/.cs/.command 强制下载或中文乱码，支持 #L16 跳转）
        raw_mode = (qs.get("raw") or [""])[0] == "1"
        if ext in SOURCE_VIEW_EXTS | {".csv", ".def", ".glsl", ".cjs"} and not raw_mode and target.stat().st_size <= 2 * 1024 * 1024:
            src_text = target.read_text(encoding="utf-8", errors="replace")
            body_html = render_source_file_html(src_text, rel_posix)
            page = self._render_doc_page(target.name, rel_posix, body_html, [])
            self._send_html(page, head_only=head_only)
            return

        # 5c) 受控静态文件：先打开文件再 fstat 防并发修改导致 HTTP/1.1 Content-Length 失配
        try:
            fh = target.open("rb")
        except OSError:
            self.send_error(404, f"Not found: {rel_posix}")
            return
        with fh:
            st = os.fstat(fh.fileno())
            if st.st_size > MAX_STATIC_BYTES:
                self.send_error(413, "File exceeds static serve limit")
                return

            etag = f'W/"{st.st_mtime_ns:x}-{st.st_size:x}"'
            if self.headers.get("If-None-Match") == etag:
                self.send_response(304)
                self.send_header("ETag", etag)
                self.end_headers()
                return

            if ext in SOURCE_VIEW_EXTS:
                ctype = "text/plain; charset=utf-8"
            else:
                ctype, _ = mimetypes.guess_type(str(target))
                ctype = ctype or "application/octet-stream"
                if ctype.startswith(("text/", "application/javascript", "application/json")) and "charset=" not in ctype:
                    ctype += "; charset=utf-8"

            if "/vendor/" in f"/{rel_posix}" or rel_posix.startswith("docs/wiki/assets/"):
                cache_ctrl = "public, max-age=86400"
            else:
                cache_ctrl = "no-cache"

            self.send_response(200)
            self.send_header("Content-Type", ctype)
            self.send_header("Cache-Control", cache_ctrl)
            self.send_header("ETag", etag)
            self.send_header("X-Content-Type-Options", "nosniff")
            self.send_header("Content-Length", str(st.st_size))
            self.end_headers()
            if head_only:
                return
            try:
                shutil.copyfileobj(fh, self.wfile, length=64 * 1024)
            except (BrokenPipeError, ConnectionResetError):
                self.close_connection = True


class ReusableHTTPServer(http.server.ThreadingHTTPServer):
    allow_reuse_address = True
    daemon_threads = True


def main() -> None:
    global ALLOW_REMOTE_WRITES
    parser = argparse.ArgumentParser(description="SAO 本地 3D 空间 Wiki 浏览器服务")
    parser.add_argument("--host", default="127.0.0.1")
    parser.add_argument("--port", type=int, default=46188)
    args = parser.parse_args()
    if args.host not in ("127.0.0.1", "localhost", "::1"):
        sys.stderr.write(f"[WARN] 监听地址 {args.host} 非本机回环，已保持写 API 仅允许本机来源。\n")
        ALLOW_REMOTE_WRITES = False
    with ReusableHTTPServer((args.host, args.port), WikiHandler) as httpd:
        print(f"SAO_WIKI_READY http://{args.host}:{args.port}/ hash={SCRIPT_HASH}", flush=True)
        httpd.serve_forever()


if __name__ == "__main__":
    main()

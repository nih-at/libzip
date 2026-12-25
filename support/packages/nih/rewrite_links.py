from urllib.parse import urlsplit, urlunsplit

from typing import Mapping, Any
from markdown import Extension, Markdown
from markdown.treeprocessors import Treeprocessor


class RewriteLinks(Treeprocessor):
    def __init__(self, md: Markdown, config: Mapping[str, Any]):
        """Initializes a RewriteLinks instance.
        
        Arguments:
            md: The markdown instance.
            config: The configuration for the man page processor.
        """
        self.md = md
        self.config = config
        self.rules = {}
        for old, new in self.config.get("rules", {}).items():
            if not old.endswith("/"):
                old += "/"
            self.rules[old] = new

    def run(self, root):
        for link in root.iter("a"):
            parts = urlsplit(link.get("href", ""))
            if (parts.scheme or parts.netloc or not parts.path.endswith(".md")):
                continue

            for old, new in self.rules.items():
                if parts.path.startswith(old):
                    page = parts.path.removeprefix(old)[:-3]
                    if page == "index":
                        page = ""
                    elif page.endswith("/index"):
                        page = page[:-5]
                    else:
                        page += "/"

                    link.set(
                        "href",
                        urlunsplit(("", "", "/" + page, parts.query, parts.fragment)),
                    )
                    break


class RewriteLinksExtension(Extension):
    """A markdown extension that adds support for rewriting links."""

    def __init__(self, *args, **kwargs):
        """Initializes a RewriteLinksExtension instance."""
        self.config = kwargs

    def extendMarkdown(self, md):
        """Registers the RewriteLinks processor with the markdown parser."""

        md.registerExtension(self)
        md.treeprocessors.register(RewriteLinks(md, self.config), "rewrite_links", 0.001)


def makeExtension(**kwargs):
    return RewriteLinksExtension(**kwargs)
#!/usr/bin/env python3
"""
Extract CMAKE_EXPERIMENTAL_CXX_IMPORT_STD UUID from each CMake version tag
by reading Help/dev/experimental.rst from the remote GitHub repo.

Repo: https://github.com/Kitware/CMake
File: Help/dev/experimental.rst (per tag)
"""

import re
import requests

# -----------------------------------------------------------------------------
# CONFIG
# -----------------------------------------------------------------------------

GITHUB_OWNER = "Kitware"
GITHUB_REPO = "CMake"
RST_PATH_IN_REPO = "Help/dev/experimental.rst"

# Section header for import std
CMAKE_EXPERIMENTAL_VAR = "CMAKE_EXPERIMENTAL_CXX_IMPORT_STD"

# Regex to capture the UUID from a line like:
#   - value ``d0edc3af-4c50-42ea-a356-e2862fe7a444``.
UUID_LINE_PATTERN = re.compile(
    r"^\s*-\s*value\s*``([0-9a-fA-F-]+)``\s*\.?\s*$"
)

# -----------------------------------------------------------------------------
# FUNCTIONS
# -----------------------------------------------------------------------------

def list_version_tags() -> list[str]:
    """
    Fetch all tags from the GitHub repo and return a sorted list of version tags >= v3.3.0.
    Uses the GitHub Tags API (paginated).
    """
    url = f"https://api.github.com/repos/{GITHUB_OWNER}/{GITHUB_REPO}/tags"
    tags = []

    while url:
        resp = requests.get(url, timeout=3)
        resp.raise_for_status()
        data = resp.json()
        for t in data:
            name = t["name"]
            
            # Check for v3.3.0 or greater ---
            if name.startswith("v"):
                try:
                    # Remove 'v' prefix
                    version_str = name[1:]
                    print(f"Checking version: {version_str}")
                    parts = version_str.split(".")
                    
                    # We need at least major and minor version to proceed
                    if len(parts) >= 2:
                        major = int(parts[0])
                        minor = int(parts[1])
                        patch = int(parts[2])

                        if (major > 3 or (major == 3 and minor >= 30) and patch >= 0):
                            tags.append(name)
                            print(f"Added tag: {name}")
                except ValueError:
                    # Ignore tags that don't follow standard numeric versioning
                    continue

        # Pagination via Link header
        url = None
        if "Link" in resp.headers:
            links = requests.utils.parse_header_links(resp.headers["Link"])
            for link in links:
                if link.get("rel") == "next":
                    url = link["url"]
                    break

    # Sort by semantic version
    def version_key(tag: str):
        s = tag.lstrip("v")
        parts = s.split(".")
        try:
            # Convert parts to integers for correct numerical sorting
            return tuple(int(p) for p in parts)
        except ValueError:
            # Fallback for non-standard versions
            return (0,)

    return sorted(tags, key=version_key)


def fetch_rst_for_tag(tag: str) -> str | None:
    """
    Fetch the raw content of Help/dev/experimental.rst for a given tag.
    Returns the text content or None if the file does not exist.
    """
    # Use GitHub's raw content URL for a specific tag
    url = (
        f"https://raw.githubusercontent.com/{GITHUB_OWNER}/{GITHUB_REPO}"
        f"/refs/tags/{tag}/{RST_PATH_IN_REPO}"
    )
    resp = requests.get(url, timeout=3)
    if resp.status_code == 404:
        return None
    resp.raise_for_status()
    return resp.text


def extract_uuid(content: str) -> str | None:
    """
    Extract the UUID value for CMAKE_EXPERIMENTAL_CXX_IMPORT_STD
    from the given experimental.rst file content.
    Returns None if not found.
    """
    lines = content.splitlines()
    uuid = None

    found_marker = False

    for i, line in enumerate(lines):
        # 1. Check if the line contains the marker
        if CMAKE_EXPERIMENTAL_VAR in line:
            found_marker = True
            # The UUID should be on the *next* line
            if i + 1 < len(lines):
                next_line = lines[i + 1].strip()
                # 2. Check if the next line looks like a UUID line (e.g., starts with "* value ``...")
                if next_line.startswith("* value ``"):
                    # 3. Extract the UUID from the next line
                    # Pattern to capture content between `` and ``
                    match = re.search(r"``(.*?)``", next_line)
                    if match:
                        uuid = match.group(1)
                        # We found the UUID, we can stop searching
                        break
            # If we found the marker but couldn't find a valid UUID on the next line,
            # we continue, but we've processed this marker line.

    return uuid


def main():
    version_tags = list_version_tags()

    print("Version\tUUID (CMAKE_EXPERIMENTAL_CXX_IMPORT_STD)")
    for tag in version_tags:
        rst_content = fetch_rst_for_tag(tag)
        if rst_content is None:
            print(f"{tag}\tMISSING_FILE")
            continue
        uuid = extract_uuid(rst_content)
        print(f"{tag}\t{uuid or 'MISSING_UUID'}")


if __name__ == "__main__":
    main()

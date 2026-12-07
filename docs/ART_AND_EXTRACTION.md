# Artwork and local extraction

The public repository is intended to contain code, layouts, and artwork
authorized for redistribution. The current artwork was created for the project
by lincolnpomper with assistance from Codex. Future artwork contributions
should credit their creators and document the applicable permissions. ROMs,
saves, extracted game graphics,
and screenshots that have not been cleared for publication belong outside the
public package. Review existing files before publishing; a working asset is not
necessarily cleared for redistribution. Third-party dependencies retain their
own licenses and notices.

For each asset intended for publication, document its author, source, license,
and any required permission. Even original artwork depicting recognizable game
characters or closely following existing sprites may involve third-party rights.
Availability elsewhere does not establish permission to redistribute it.

Use artwork authorized for assets included in the repository.
Keep local references, captures, and game-derived assets separate from the public
package, and do not include them in releases or commits without review. An ignore
rule is only a safeguard: it does not remove already tracked files or material
from Git history. Review the proposed changes, release contents, and history
before publication.

## Future local extraction

A future user-facing tool may extract graphics from a user's own compatible game
file on their computer, use them to fill missing theme or layout assets, and
prepare a local deployment to their console. The tool and that deployment workflow
are not implemented yet. Game-derived inputs and outputs remain local and are
not added to the public repository. Version-specific extraction must identify the
input by hash and use a matching recipe.

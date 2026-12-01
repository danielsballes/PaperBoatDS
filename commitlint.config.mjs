// Conventional Commits: https://www.conventionalcommits.org/en/v1.0.0/
// The type decides the next release (see .releaserc.json):
//   fix -> patch, feat -> minor, `!` or "BREAKING CHANGE:" -> major.
export default {
    extends: ["@commitlint/config-conventional"],
    rules: {
        // Scopes are optional and free-form, but stick to the usual ones where they fit:
        // android, extractor, render, save, lang, ui, build, ci, deps, release.
        "scope-case": [2, "always", "kebab-case"],
    },
    // Dependabot writes its own messages: the header follows our types
    // (.github/dependabot.yml), but the body has release-note lines over 100
    // characters that we don't control.
    ignores: [(message) => message.includes("Signed-off-by: dependabot[bot]")],
};

# Copr "make_srpm" source: builds the SRPM from this checkout, so a push (webhook)
# rebuilds the current code. On a commit that isn't the release tag, the release
# gets a snapshot suffix, so each push is a newer package than the last.
spec ?= packaging/suzune.spec
outdir ?= .

srpm:
	dnf -y install git rpm-build
	git config --global --add safe.directory '*'
	version=$$(rpmspec -q --qf '%{version}\n' --srpm $(spec) 2>/dev/null || sed -n 's/^Version: *//p' $(spec)); \
	snap="%{nil}"; \
	if ! git describe --exact-match --tags --match "v$$version" >/dev/null 2>&1; then \
		snap=".$$(date -u +%Y%m%d%H%M).git$$(git rev-parse --short HEAD)"; fi; \
	src=$$(mktemp -d); \
	git archive --prefix=suzune-$$version/ -o $$src/suzune-$$version.tar.gz HEAD; \
	rpmbuild -bs --define "_sourcedir $$src" --define "_srcrpmdir $(outdir)" --define "snap $$snap" $(spec)

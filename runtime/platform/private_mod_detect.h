#ifndef VITANUM_PRIVATE_MOD_DETECT_H
#define VITANUM_PRIVATE_MOD_DETECT_H

/* Auto-detects the optional gitignored local-mods/private/ private mod pack.
 * - Local workspace (with local-mods/private/ present): builds the full
 *   private mod pack transparently without altering the build or VPK pipeline.
 * - Clean public git clone (or -DVITANUM_DISABLE_PRIVATE_MOD=1): compiles as a
 *   100% vanilla Pokemon Platinum Vita port + data-driven external mod loader. */
#if !defined(VITANUM_DISABLE_PRIVATE_MOD) && defined(__has_include)
#  if __has_include("../../local-mods/private/code/custom_encounters_private.inc")
#    define VITANUM_HAS_PRIVATE_MOD 1
#  endif
#endif

#ifndef VITANUM_HAS_PRIVATE_MOD
#  define VITANUM_HAS_PRIVATE_MOD 0
#endif

#endif /* VITANUM_PRIVATE_MOD_DETECT_H */

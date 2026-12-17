# Increment both values for every distributable image. Never reuse a number.
set(PROJECT_VER "4.0.7-thread-ota")
set(PROJECT_VER_NUMBER 40007)
# First signed release: it and every later release must carry a signature from
# the same key, because each signed image verifies its successor before Apply.
# 0 = signing not adopted yet. Never lower it once a signed release shipped.
set(SIGNED_IMAGES_FROM 40007)

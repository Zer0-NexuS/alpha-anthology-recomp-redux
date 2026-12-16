#pragma once
#ifdef ALPHA_COLLECTION_SFZ3MIX
#define ALPHA_BETA_LABEL "RC1.2.3"
#define ALPHA_BUILD_ID "Alpha-Anthology-RC1.2.3"
#else
#define ALPHA_BETA_LABEL "RC1.1"
#define ALPHA_BUILD_ID "Alpha-Anthology-RC1.1"
#endif
#define ALPHA_COLLECTION_TITLE "Street Fighter Alpha Anthology (" ALPHA_BETA_LABEL ")"
#ifndef ALPHA_LOG_BUILD
#define ALPHA_LOG_BUILD ALPHA_BUILD_ID
#endif

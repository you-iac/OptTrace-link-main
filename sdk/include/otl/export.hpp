#pragma once

#if defined(_WIN32)
#if defined(OTL_SDK_STATIC)
#define OTL_SDK_API
#elif defined(OTL_SDK_BUILD)
#define OTL_SDK_API __declspec(dllexport)
#else
#define OTL_SDK_API __declspec(dllimport)
#endif
#else
#define OTL_SDK_API __attribute__((visibility("default")))
#endif

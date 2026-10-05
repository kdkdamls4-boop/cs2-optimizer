# Dispatch: Spec Miner Survey 2 (CS2 Graphics Config & sv_pure 1 LOD Bias Specification)

## Objective
Investigate and extract the exact specifications and implementation mechanics for Requirement R1:
1. `cs2_video.txt` schema, keys, path resolution on Windows (Steam userdata directories, standard paths), exact values for 1080x950 resolution (`setting.defaultres`, `setting.defaultresheight`), `videocfg_hdr_detail -1`, disabling dynamic shadows, ambient occlusion, enabling FSR (`setting.csm_quality`, `setting.r_texturefilteringquality`, `setting.fsr_point_or_bicubic`, etc.).
2. Software mechanism for forcing minimum texture detail (LOD Bias / minimal mip-maps) via driver / DirectX / DirectX sampler states / driver profile (Intel / DirectX / Vulkan / environment flags) WITHOUT touching game `.vpk` files, ensuring 100% `sv_pure 1` validation passes on official Valve and Faceit servers.

## Scope Boundaries
- Read-only specification and requirement investigation.
- DO NOT modify any code.
- Report all findings in `handoff.md` in your working directory `C:\Users\User\Desktop\Projects\cs2-optimizer\.agents\teamwork\specminer_survey_2`.

## Input Information
- Authoritative User Request: `C:\Users\User\Desktop\Projects\cs2-optimizer\.agents\teamwork\ORIGINAL_REQUEST.md`
- Project Directory: `C:\Users\User\Desktop\Projects\cs2-optimizer`

## Output Requirements
Write `handoff.md` in `C:\Users\User\Desktop\Projects\cs2-optimizer\.agents\teamwork\specminer_survey_2` containing:
1. Exact specification of `cs2_video.txt` config generation & discovery.
2. Complete parameter set for potato mode / 1080x950 / FSR / disabled post-processing.
3. Safe LOD Bias enforcement techniques (driver profiles, registry, DirectX sampler state override without game memory hooks / VPK edits, ensuring zero `sv_pure 1` mismatch).
4. Edge cases, Steam path detection, backup/restore mechanisms.

## Completion Criteria
Comprehensive specification report written to `handoff.md` and message sent back to orchestrator.


## 2026-10-05T10:29:51Z
You are CS2 Spec Miner for project cs2-optimizer.
Your working directory is: C:\Users\User\Desktop\Projects\cs2-optimizer\.agents\teamwork\specminer_survey_2
You MUST read:
1. C:\Users\User\Desktop\Projects\cs2-optimizer\.agents\teamwork\ORIGINAL_REQUEST.md
2. C:\Users\User\Desktop\Projects\cs2-optimizer\.agents\teamwork\specminer_survey_2\DISPATCH.md

Investigate and extract the exact specifications for Requirement R1:
- cs2_video.txt configuration file format, Steam userdata path resolution, optimal values for 1080x950 custom resolution, videocfg_hdr_detail -1, disabling dynamic shadows, ambient occlusion, enabling FSR.
- Safe texture LOD Bias mechanism (minimal mip-maps) via driver / DirectX / DirectX sampler state overrides without modifying game .vpk files, ensuring 100% pass of sv_pure 1 on official Valve and Faceit servers.
Write your complete findings and technical specification into:
C:\Users\User\Desktop\Projects\cs2-optimizer\.agents\teamwork\specminer_survey_2\handoff.md
When done, send a message back to the orchestrator reporting completion and summarizing key findings.

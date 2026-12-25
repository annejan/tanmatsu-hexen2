// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: BSD-2-Clause
#pragma once

// One line in the log with what the files cost since the start, when it
// changed since the last call: opens, opens answered by the pool, bytes read
// and the time in fread().
void h2_files_log(void);

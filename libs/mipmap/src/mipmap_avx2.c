/******************************************************************************
 *
 * Project:  OpenCPN
 * Purpose:  efficient mipmap generation for use by opengl
 * Author:   Sean D'Epagnier
 *
 ***************************************************************************
 *   Copyright (C) 2015 by Sean D'Epagnier                                 *
 *                                                                         *
 *   This program is free software; you can redistribute it and/or modify  *
 *   it under the terms of the GNU General Public License as published by  *
 *   the Free Software Foundation; either version 2 of the License, or     *
 *   (at your option) any later version.                                   *
 *                                                                         *
 *   This program is distributed in the hope that it will be useful,       *
 *   but WITHOUT ANY WARRANTY; without even the implied warranty of        *
 *   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the         *
 *   GNU General Public License for more details.                          *
 *                                                                         *
 *   You should have received a copy of the GNU General Public License     *
 *   along with this program; if not, write to the                         *
 *   Free Software Foundation, Inc.,                                       *
 *   51 Franklin Street, Fifth Floor, Boston, MA 02110-1301,  USA.         *
 ***************************************************************************
 */

#include <string.h>
#include "mipmap.h"

#if defined(__AVX2__) || (defined(__MSVC__) &&  (_MSC_VER >= 1700))
#include <immintrin.h>

// typically 16 times faster than generic
void MipMap_32_avx2( int width, int height, unsigned char *source, unsigned char *target )
{
    if(width < 16 || (width & 15) != 0) {
        MipMap_32_sse2(width, height, source, target);
        return;
    }

    int newwidth = width / 2;
    int newheight = height / 2;
    int stride = width * 4;

    unsigned char *s = target;
    unsigned char *t = source;
    unsigned char *u = t+stride;

    int y, x;
    for( y = 0; y < newheight; y++ ) {
        for( x = 0; x < newwidth; x+=8 ) {
            __m256i a0 = _mm256_loadu_si256((const __m256i *)t);
            __m256i a1 = _mm256_loadu_si256((const __m256i *)(t + 32));
            __m256i a2 = _mm256_loadu_si256((const __m256i *)u);
            __m256i a3 = _mm256_loadu_si256((const __m256i *)(u + 32));

            // average first and second scan lines
            a0 = _mm256_avg_epu8(a0, a2);
            a1 = _mm256_avg_epu8(a1, a3);

            // separate even and odd 32-bit pixels within each 128-bit lane
            __m256 f0 = _mm256_castsi256_ps(a0);
            __m256 f1 = _mm256_castsi256_ps(a1);
            __m256i evens = _mm256_castps_si256(
                _mm256_shuffle_ps(f0, f1, _MM_SHUFFLE(2, 0, 2, 0)));
            __m256i odds = _mm256_castps_si256(
                _mm256_shuffle_ps(f0, f1, _MM_SHUFFLE(3, 1, 3, 1)));

            // average even and odd pixels, then restore cross-lane order:
            // [q0,q1,q4,q5 | q2,q3,q6,q7] -> [q0,q1,q2,q3 | q4,q5,q6,q7]
            __m256i avg = _mm256_avg_epu8(evens, odds);
            __m256i res = _mm256_permute4x64_epi64(avg, _MM_SHUFFLE(3, 1, 2, 0));

            _mm256_storeu_si256((__m256i *)s, res);

            s+=32;
            t+=64;
            u+=64;
        }
        t += stride;
        u += stride;
    }
}
#endif

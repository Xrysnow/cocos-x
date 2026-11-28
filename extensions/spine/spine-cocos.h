/******************************************************************************
 * Spine Runtimes License Agreement
 * Last updated September 24, 2021. Replaces all prior versions.
 *
 * Copyright (c) 2013-2021, Esoteric Software LLC
 *
 * Integration of the Spine Runtimes into software or otherwise creating
 * derivative works of the Spine Runtimes is permitted under the terms and
 * conditions of Section 2 of the Spine Editor License Agreement:
 * http://esotericsoftware.com/spine-editor-license
 *
 * Otherwise, it is permitted to integrate the Spine Runtimes into software
 * or otherwise create derivative works of the Spine Runtimes (collectively,
 * "Products"), provided that each user of the Products must obtain their own
 * Spine Editor license and redistribution of the Products in any form must
 * include this license and copyright notice.
 *
 * THE SPINE RUNTIMES ARE PROVIDED BY ESOTERIC SOFTWARE LLC "AS IS" AND ANY
 * EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED
 * WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE
 * DISCLAIMED. IN NO EVENT SHALL ESOTERIC SOFTWARE LLC BE LIABLE FOR ANY
 * DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES
 * (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES,
 * BUSINESS INTERRUPTION, OR LOSS OF USE, DATA, OR PROFITS) HOWEVER CAUSED AND
 * ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
 * (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF
 * THE SPINE RUNTIMES, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 *****************************************************************************/

#ifndef SPINE_COCOS_H_
#define SPINE_COCOS_H_

#include "cocos.h"
#include <spine/spine.h>

#include <spine/SkeletonRenderer.h>
#include <spine/SkeletonBatch.h>
#include <spine/SkeletonTwoColorBatch.h>

#include <spine/SkeletonAnimation.h>

namespace spine {
	class SP_API CocosAtlasAttachmentLoader : public AtlasAttachmentLoader {
	public:
		CocosAtlasAttachmentLoader(Atlas *atlas);
		virtual ~CocosAtlasAttachmentLoader();
		virtual void configureAttachment(Attachment *attachment);
	};

	class SP_API CocosTextureLoader : public TextureLoader {
	public:
		CocosTextureLoader();

		virtual ~CocosTextureLoader();

		virtual void load(AtlasPage &page, const String &path);

		virtual void unload(void *texture);
	};

	class SP_API CocosExtension : public DefaultSpineExtension {
	public:
		CocosExtension();

		virtual ~CocosExtension();

	protected:
		virtual char *_readFile(const String &path, int *length);
	};
}// namespace spine

#endif /* SPINE_COCOS_H_ */

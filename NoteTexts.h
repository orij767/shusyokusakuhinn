#pragma once
// NoteTexts.h : メモ(各ステージの小部屋の机)と、プロローグの会話の文章
//   このファイルは UTF-8(BOM付き)。日本語は JP() で u8 文字列にする
//   id 0-2: 地下トンネル(旧トンネル管理人) / 3-5: 下水道(作業員・緊急避難路) / 6-9: 地下施設(研究記録)
#include "StealthCore.h"

#ifndef JP
#define JP(s) reinterpret_cast<const char*>(u8##s)
#endif

namespace NoteTexts
{
	struct Note { const char* titleJp; const char* bodyJp; const char* titleEn; const char* bodyEn; };
	// 読んだあとの、主人公のひとこと
	struct Comment { const char* jp; const char* en; };

	inline const Note& Get(int id)
	{
		static const Note notes[kNoteCount] = {
			// ---- 地下トンネル: 旧トンネル管理人 ----
			{ JP("管理日誌 ― 3月2日"),
			  JP("排水トンネル第七区画、夜間巡回。\n\n"
			     "北側の壁に、白い糸のようなものが張っているのを確認。\n"
			     "カビの一種かと思ったが、指でつまむと驚くほど強い。\n"
			     "ほうきで払っても、翌日にはまた張っている。\n\n"
			     "清掃業者に連絡。返事はまだない。\n"
			     "――管理人 森下"),
			  "Maintenance Log - March 2",
			  "Night patrol, drainage tunnel section 7.\n\nFound something like white threads on the north wall.\n"
			  "I thought it was mold, but it is incredibly strong.\nI swept it away; by morning it was back.\n\n"
			  "Called the cleaners. No reply yet.\n- Morishita, caretaker" },
			{ JP("管理日誌 ― 3月9日"),
			  JP("糸が増えている。天井まで覆われた区画もある。\n"
			     "夜になると、天井のほうから乾いた音がする。\n"
			     "カサ、カサ、と何かが這う音だ。\n\n"
			     "今日、側溝で頭蓋骨を見つけた。犬か猫のものだと思いたい。\n\n"
			     "上に報告したら、こう言われた。\n"
			     "「北の施設の件には触れるな。トンネルは近く閉鎖する」\n"
			     "北の施設とは、何のことだ。"),
			  "Maintenance Log - March 9",
			  "The threads are spreading. Some sections are covered up to the ceiling.\n"
			  "At night there is a dry sound from above. Something crawling.\n\n"
			  "Found a skull in the gutter today. I want to believe it was a dog's.\n\n"
			  "When I reported it, I was told: \"Stay out of the northern facility matter.\n"
			  "The tunnel will be closed soon.\" What northern facility?" },
			{ JP("管理人の走り書き"),
			  JP("やつらは光には寄ってこない。音だ。足音に寄ってくる。\n\n"
			     "天井に張りついている連中は、しゃがんで息を殺していれば\n"
			     "すぐ下を通っても気づかない。\n"
			     "それと、この小部屋の中には入ってこない。理由はわからない。\n\n"
			     "走るな。見つかったら、近くの小部屋へ逃げこめ。\n\n"
			     "下水道へ抜ける縦穴は、トンネルのいちばん奥だ。\n"
			     "俺はもう、そこまで行けそうにない。"),
			  "Caretaker's Scrawl",
			  "They are not drawn to light. It is sound. Footsteps.\n\n"
			  "The ones on the ceiling won't notice you if you crouch and hold your breath,\neven passing right beneath them.\n"
			  "And they never come into these small rooms. I don't know why.\n\n"
			  "Don't run. If they see you, hide in the nearest room.\n\n"
			  "The shaft down to the sewer is at the far end of the tunnel.\nI don't think I can make it that far." },
			// ---- 下水道: 作業員のメモ・緊急避難路 ----
			{ JP("下水道作業員のメモ"),
			  JP("第三水路の点検中、相棒の田村が水に引きずりこまれた。\n"
			     "ほんの一瞬だった。膝までしかない水なのに。\n\n"
			     "水の中にも、いる。\n\n"
			     "水面が揺れたら、すぐに離れろ。\n"
			     "あいつらは水の中を通って、思いもしない所から出てくる。\n"
			     "この鉄格子の小部屋は安全だ。格子の戸を閉めておけ。"),
			  "Sewer Worker's Note",
			  "During the inspection of channel 3, Tamura was dragged under the water.\n"
			  "It took a second. The water is only knee-deep.\n\nThey are in the water too.\n\n"
			  "If the surface ripples, get away.\nThey travel through the water and come out where you least expect.\n"
			  "This barred room is safe. Keep the gate shut." },
			{ JP("掲示 ― 緊急避難経路について"),
			  JP("本下水道は、災害時における緊急避難経路として指定されています。\n\n"
			     "・避難の際は、大水路を北へ進んでください。\n"
			     "・大水路の先は、北部地下施設への連絡通路につながっています。\n"
			     "・連絡通路より先は、施設関係者以外の立ち入りを禁止します。\n\n"
			     "――市 上下水道局\n\n"
			     "(下に、赤いペンで書き足されている)\n"
			     "大水路は通るな。天井を見るな。"),
			  "Notice - Emergency Evacuation Route",
			  "This sewer is designated as an emergency evacuation route in case of disaster.\n\n"
			  "- Proceed north through the great channel.\n- The great channel connects to the northern underground facility.\n"
			  "- Beyond the connecting passage, authorized personnel only.\n\n- City Water Bureau\n\n"
			  "(Added below in red pen)\nDon't go through the great channel. Don't look at the ceiling." },
			{ JP("作業員の日記"),
			  JP("大水路の天井から、頭蓋骨がぶら下がっている。\n"
			     "糸で吊るされている。誰が、何のために。\n\n"
			     "昨日は三つだった。今日は五つある。\n\n"
			     "懐中電灯を向けたら、目の奥がかすかに光った気がした。\n"
			     "気のせいだ。頭蓋骨が動くはずがない。\n\n"
			     "……でも、頼むから、あの下を通るときは急いでくれ。\n"
			     "振り向いてはいけない。"),
			  "Worker's Diary",
			  "Skulls hang from the ceiling of the great channel, strung up on threads.\nWho would do that? Why?\n\n"
			  "Yesterday there were three. Today there are five.\n\n"
			  "When I shone my light on them, something glowed deep in the sockets.\n"
			  "My imagination. Skulls don't move.\n\nBut please, when you pass under them, hurry.\nDon't look back." },
			// ---- 地下施設: 研究記録 ----
			{ JP("研究記録 No.12 ―「アラクネ」"),
			  JP("個体A-01。所長が、この施設を建てる前から地下で保護していたという。\n"
			     "上半身は人の少女、下半身は巨大な節足動物の形をしている。\n\n"
			     "所長は彼女を「しず」と呼んでいた。\n"
			     "名前を呼ぶと、目を閉じたまま、こちらへ顔を向ける。\n\n"
			     "所長が研究室に来なくなってから、上は成果を急がせている。\n"
			     "私は、あの子の目を見ることができない。"),
			  "Research Log No.12 - ARACHNE",
			  "Specimen A-01. The director says he had been sheltering her underground since before this facility was built.\n"
			  "Upper body of a young girl; lower body of a giant arthropod.\n\n"
			  "The director called her \"Shizu\".\nWhen you call that name, she turns her face to you, eyes still closed.\n\n"
			  "Since the director stopped coming to the lab, the people upstairs have been pushing for results.\nI can no longer look her in the eye." },
			{ JP("研究記録 No.27 ― 増殖について"),
			  JP("A-01が産んだ個体群について。\n\n"
			     "幼体は、自らの外骨格を作らない。\n"
			     "代わりに、死骸の頭蓋骨の中に体を収め、それを殻として背負う。\n"
			     "人の頭蓋骨が、もっとも好まれる。\n\n"
			     "増殖の速度は予測を大きく上回っている。\n"
			     "餌の供給を止めても、個体数は減らない。\n"
			     "何を食べているのかは、まだわかっていない。"),
			  "Research Log No.27 - On Proliferation",
			  "Regarding the brood produced by A-01.\n\nThe young grow no exoskeleton of their own.\n"
			  "Instead they nest inside the skulls of the dead and carry them as shells.\nHuman skulls are preferred.\n\n"
			  "They multiply far faster than predicted.\nEven with the food supply cut, their numbers do not fall.\n"
			  "We still do not know what they are eating." },
			{ JP("所長への緊急報告"),
			  JP("封じ込めに失敗しました。\n\n"
			     "A-01が研究室の天井に巣を張り、そこから動きません。\n"
			     "職員七名と連絡が取れません。\n"
			     "幼体の一部は排水網へ逃げ出し、回収できていません。\n\n"
			     "地上へ通じるトンネルと下水道を、ただちに閉鎖してください。\n"
			     "研究室は放棄します。\n\n"
			     "(返信はない)"),
			  "Emergency Report to the Director",
			  "Containment has failed.\n\nA-01 has built a nest on the laboratory ceiling and will not leave it.\n"
			  "We have lost contact with seven staff members.\nPart of the brood escaped into the drainage network and cannot be recovered.\n\n"
			  "Seal the tunnels and sewers to the surface immediately.\nThe laboratory is to be abandoned.\n\n(There was no reply)" },
			{ JP("血のついたメモ"),
			  JP("あの子は、まだ「ここから出して」と呼んでいる。\n\n"
			     "研究室の奥、巣の真下を抜けた先に、地上への脱出通路がある。\n"
			     "出口は北だ。広い通路を、まっすぐ。\n\n"
			     "あの子は天井から降りてくる。\n"
			     "糸を吐いてきたら、横へ跳べ。立ち止まるな。振り返るな。\n\n"
			     "通路の先に、所長の住まいがある。\n"
			     "すべての記録は、そこにあるはずだ。"),
			  "Bloodstained Note",
			  "She is still crying, \"Let me out.\"\n\n"
			  "Past the nest at the back of the laboratory is the escape passage to the surface.\n"
			  "The exit is north. Straight down the wide passage.\n\n"
			  "She will come down from the ceiling. If she spits her threads, dive aside.\nDon't stop. Don't look back.\n\n"
			  "Beyond the passage is the director's residence.\nAll the records should be there." },
			// ---- 責任者の家: 研究データ・所長の日記 ----
			{ JP("所長の手記 ― 一冊目"),
			  JP("研究所を辞めた私は、誰にも見られずに研究できる場所を探していた。\n"
			     "調べてゆくうちに、山のふもとの地下に、誰も知らない空洞を見つけた。\n"
			     "ここを、私だけの施設の起点にする。\n\n"
			     "施設とは名ばかりだ。地下はほとんど真っ暗で、明かりはランプがひとつ。\n"
			     "奥には、奇妙な石の祭壇があった。\n"
			     "調べるのは明日にして、その夜はそのまま眠った。\n\n"
			     "――夜中、少女の声で目が覚めた。"),
			  "Director's Journal - Volume 1",
			  "After leaving the institute, I searched for a place where I could research unseen.\n"
			  "In time I found an unknown cavern beneath the foot of the mountain.\nThis would be the start of my own facility.\n\n"
			  "A facility in name only. It was almost pitch dark, with a single lamp.\nDeep inside stood a strange stone altar.\n"
			  "I decided to examine it in the morning, and went to sleep.\n\n-- In the night, a girl's voice woke me." },
			{ JP("所長の手記 ― 観察記録"),
			  JP("声の先にいたのは、上半身が娘、下半身が蜘蛛の体をした「彼女」だった。\n"
			     "私は彼女を施設に閉じこめた。\n"
			     "この体を調べあげれば、私は世界で初めての研究者になれる。\n\n"
			     "話せるのか。何が好きなのか。人の心は残っているのか。色々試した。\n"
			     "成果はない。話さない。いつも目を閉じている。何を与えても、食べない。\n\n"
			     "ただ、閉じこめた壁ぎわに、毎日、糸で文字が書かれている。\n"
			     "「かぞくに あいたい」「わたしの からだを かえして」\n"
			     "文字は日に日に増えていく。彼女の頬は、濡れていた。"),
			  "Director's Journal - Observations",
			  "At the end of the voice was \"her\": a girl above, a spider below.\nI locked her inside the facility.\n"
			  "If I could unravel this body, I would be the first researcher in the world to do so.\n\n"
			  "Can she speak? What does she like? Does a human heart remain? I tried everything.\n"
			  "No results. She does not speak. Her eyes are always closed. She eats nothing.\n\n"
			  "But every day, on the wall where I keep her, words are written in silk:\n"
			  "\"I want to see my family.\" \"Give me back my body.\"\nThere are more each day. Her cheeks were wet." },
			{ JP("祭壇の古文書(所長による写し)"),
			  JP("「村の地下に女郎蜘蛛さま、おわします。\n"
			     "年にひとたび、数え十二の娘を白き衣にて祭壇へ送るべし。」\n\n"
			     "(最後の頁、別の筆跡で)\n"
			     "「しず、十二。泣いていやがるを、縄にて引く。」\n"
			     "「その夜より、祭壇の闇より大いなる蜘蛛あらわれ、村を襲う。」\n\n"
			     "――かつてここには、糸繰村という村があったのだ。\n"
			     "彼女は、この村の娘だった。\n"
			     "これが、原因だったのか。"),
			  "The Altar Records (copied by the director)",
			  "\"Beneath the village dwells the Lady Jorogumo.\nOnce a year, send a girl of twelve to the altar in white.\"\n\n"
			  "(On the last page, in a different hand)\n\"Shizu, twelve. She wept and refused; we led her by rope.\"\n"
			  "\"From that night, a great spider came out of the altar's dark and fell upon the village.\"\n\n"
			  "-- There was once a village here called Itokuri.\nShe was a daughter of that village.\nSo this was the cause." },
			{ JP("所長の手記 ― 最後の頁"),
			  JP("私は研究をやめ、彼女の一時の家族になることにした。\n"
			     "名前を呼び、話しかけ、そばにいた。\n"
			     "やがて彼女は、私を慕うようになった。\n\n"
			     "だが施設が大きくなり、私は所長になった。彼女のもとへ行けなくなった。\n"
			     "研究は、雇った研究員たちに任せた。\n"
			     "中でもいちばん優秀な男は、私の椅子を狙っていた。彼女で成果をあげれば、次の所長は自分だと。\n"
			     "――それが過ちだった。\n\n"
			     "久しぶりに彼女のもとへ向かうと、あの男と研究員たちが彼女を痛めつけていた。\n"
			     "耐えきれなくなった彼女は、彼らを捕らえ、喰らった。\n"
			     "私は、逃げることしかできなかった。"),
			  "Director's Journal - The Last Page",
			  "I gave up my research and decided to become her family, for a while.\n"
			  "I called her by name, talked to her, stayed by her side.\nIn time, she came to love me.\n\n"
			  "But the facility grew, and I became its director. I could no longer go to her.\n"
			  "I left the research to the researchers I had hired.\n"
			  "The most brilliant of them wanted my seat. If he got results from her, he would be the next director.\n"
			  "-- That was my mistake.\n\n"
			  "When at last I went to her, they were tormenting her.\nUnable to bear it, she seized them, and devoured them.\n"
			  "All I could do was run." },
			{ JP("このメモを読んでくれた人へ"),
			  JP("私は逃げのびた。だがもう老いた体だ。私には、時間がない。\n\n"
			     "だから、これを読んでくれたあなたに頼みたい。\n"
			     "この地下で起きたこと。私のしてきた過ち。彼女の過去。\n"
			     "どうか、誰にも話さず、胸の内にしまっておいてほしい。\n\n"
			     "そして――\n"
			     "そばにいてやれなくて、すまなかった。\n"
			     "孤独だった私を、家族として迎えてくれて、ありがとう。\n\n"
			     "                                        娘、しずへ。"),
			  "To Whoever Reads This",
			  "I escaped. But my body is old now. I have no time left.\n\n"
			  "So I ask this of you, who has read this far.\nWhat happened down here. The mistakes I made. Her past.\n"
			  "Please, tell no one. Keep it inside you.\n\n"
			  "And --\nI am sorry I could not stay by your side.\nThank you for taking a lonely man in as your family.\n\n"
			  "                                        To my daughter, Shizu." },
		};
		return notes[(id >= 0 && id < kNoteCount) ? id : 0];
	}

	inline const Comment& CommentFor(int id)
	{
		static const Comment c[kNoteCount] = {
			{ JP("……白い糸。外で警備員が言っていたのは、これのことか。"), "White threads... so that's what the guard meant." },
			{ JP("北の施設……。このトンネルの先に、何かあるのか。"), "A northern facility... Is there something beyond this tunnel?" },
			{ JP("音を立てるな、か。……覚えておこう。"), "Don't make a sound. ...I'll remember that." },
			{ JP("水の中にも……。足もとに気をつけないと。"), "In the water too... I'll have to watch my feet." },
			{ JP("避難路が、施設につながっている……。行くしかない。"), "The evacuation route leads to the facility... No choice but to go." },
			{ JP("吊るされた頭蓋骨……。大水路は、急いで抜けよう。"), "Hanging skulls... I'll get through the great channel fast." },
			{ JP("「しず」……。所長が、名前をつけていたのか。"), "\"Shizu\"... The director gave her a name?" },
			{ JP("頭蓋骨を殻に……。あのクモたちは、ここから来たのか。"), "Skulls as shells... So that's where those spiders came from." },
			{ JP("返事はなかった……。見捨てられたのか、ここの人たちは。"), "No reply... They were abandoned down here." },
			{ JP("「ここから出して」……。あの子が、言っていたのか。"), "\"Let me out\"... she was the one saying it?" },
			{ JP("ひとりきりの地下で……少女の声。"), "Alone underground... and a girl's voice." },
			{ JP("「かぞくに あいたい」……。あの子は、ずっと泣いていたのか。"), "\"I want to see my family\"... She was crying all along." },
			{ JP("生贄……。あの子は、この村の娘だったのか。"), "A sacrifice... She was a daughter of this village." },
			{ JP("家族になった人に、置いていかれて……。"), "Left behind by the one who became her family..." },
			{ JP("……。"), "..." },
		};
		return c[(id >= 0 && id < kNoteCount) ? id : 0];
	}

	// 回想(所長の日記を読んだあと): しずの物語。絵は GameUI の DrawFlashback が描く
	struct Panel { const char* jp; const char* en; };
	inline const Panel& Flashback(int i)
	{
		static const Panel p[kFlashbackPanels] = {
			{ JP("かつて地の底に、糸繰村という村があった。\n年に一度、十二の娘を女郎蜘蛛さまへ捧げる――そんな習わしのある村だった。"),
			  "Long ago, deep underground, there was a village called Itokuri.\nEvery year it offered a girl of twelve to the Lady Jorogumo." },
			{ JP("最後に選ばれたのは、しずという娘だった。\n泣いていやがる彼女を、村人たちは縄で引いて祭壇へ送った。"),
			  "The last one chosen was a girl named Shizu.\nShe wept and refused, and the villagers dragged her to the altar by rope." },
			{ JP("祭壇の闇の中で、娘たちの恨みと蜘蛛の糸が、しずを包んだ。\nしずは、人ではないものになった。"),
			  "In the dark of the altar, the grudges of the girls and the spiders' silk wrapped around Shizu.\nShe became something no longer human." },
			{ JP("その夜、彼女は村を襲った。\n糸繰村は、一夜にして滅んだ。"),
			  "That night she fell upon the village.\nItokuri was gone by morning." },
			{ JP("それから長い時が流れた。\n研究員だった私は、誰にも見られずに研究できる場所を探し、この地下にたどり着いた。"),
			  "Many years passed.\nI, once a researcher, searched for a place to work unseen, and came to this underground." },
			{ JP("施設とは名ばかりで、地下はほとんど真っ暗だった。\n奥に奇妙な祭壇を見つけたが、私はそのまま眠りについた。"),
			  "It was a facility in name only, almost pitch dark.\nI found a strange altar deep inside, and fell asleep." },
			{ JP("夜中、少女の声で目が覚めた。\n声のほうへ向かうと――上半身が娘、下半身が蜘蛛の体をした「彼女」がいた。"),
			  "In the night, a girl's voice woke me.\nI followed it -- and found \"her\": a girl above, a spider below." },
			{ JP("私は彼女を施設に閉じこめた。\n世界で初めての研究者になれる――その欲だけで、ひそかに研究を続けた。"),
			  "I locked her inside the facility.\nDriven only by the wish to be the first in the world, I studied her in secret." },
			{ JP("話せるのか。何が好きなのか。人の心はあるのか。\nだが彼女は話さず、目を開けず、何も食べなかった。"),
			  "Can she speak? What does she like? Does she have a heart?\nShe never spoke, never opened her eyes, never ate." },
			{ JP("ある日から、閉じこめた壁ぎわに、糸で文字が書かれるようになった。\nその数は、日に日に増えていった。"),
			  "Then words began to appear in silk on the wall of her cell.\nThere were more of them every day." },
			{ JP("私は祭壇へ戻った。かつてここに村があったこと、彼女がその村の娘だったこと。\nそして、恐ろしい習わし。――これが、原因だったのか。"),
			  "I went back to the altar. There had been a village here; she had been its daughter.\nAnd that terrible custom. -- So this was the cause." },
			{ JP("私は研究をやめ、彼女の一時の家族として、彼女を育てることにした。\nやがて彼女は、私を慕うようになった。"),
			  "I gave up my research and raised her, as her family for a while.\nIn time, she came to love me." },
			{ JP("年老いて所長となった私は、彼女のそばにいられなくなった。研究は雇った研究員たちに任せた。\nその中に、所長の座を狙う優秀な男がいた。――それが、過ちだった。"),
			  "Grown old and made director, I could no longer stay with her. I left the research to the people I hired.\nAmong them was a brilliant man who wanted my seat. -- That was my mistake." },
			{ JP("成果を急いだあの男と研究員たちは、彼女を痛めつけた。耐えきれなくなった彼女は、彼らを捕らえ、喰らった。\n私は、逃げることしかできなかった。"),
			  "They tormented her. Unable to bear it, she seized them and devoured them.\nAll I could do was run." },
			{ JP("そばにいてやれなくて、すまなかった。\n孤独だった私を、家族として迎えてくれて、ありがとう。\n――娘、しずへ。"),
			  "I am sorry I could not stay by your side.\nThank you for taking a lonely man in as your family.\n-- To my daughter, Shizu." },
		};
		return p[(i >= 0 && i < kFlashbackPanels) ? i : 0];
	}

	// プロローグの会話(話す人, せりふ)
	struct Line { const char* whoJp; const char* textJp; const char* whoEn; const char* textEn; };
	inline const Line& Prologue(int i)
	{
		static const Line lines[kPrologueLines] = {
			{ JP("警備員"), JP("……あんたが、通報を受けて来た調査の人か。"), "Guard", "...You're the investigator they sent about the reports?" },
			{ JP("自分"),   JP("ええ。地下から「何かが這う音」がすると聞いて。"), "You", "Yes. I heard something has been crawling down there." },
			{ JP("警備員"), JP("三日前から、毎晩だ。最初は水道管の音だと思ってたんだがな。"), "Guard", "Every night for three days. At first I thought it was the pipes." },
			{ JP("警備員"), JP("おとといの夜、点検に入った作業員が二人、戻ってこなかった。"), "Guard", "The night before last, two maintenance workers went in. They never came out." },
			{ JP("警備員"), JP("無線に最後に入ってたのは……カサカサという音と、悲鳴だけだ。"), "Guard", "The last thing on the radio was... a rustling sound. And screaming." },
			{ JP("自分"),   JP("警察は？"), "You", "What about the police?" },
			{ JP("警備員"), JP("来たさ。中を少しのぞいて、すぐにテープを張って帰っていったよ。「上からの指示だ」ってな。"), "Guard", "They came. Took one look inside, put up the tape and left. \"Orders from above,\" they said." },
			{ JP("警備員"), JP("俺の相棒も昨日、懐中電灯ひとつで様子を見に入った。……それきりだ。"), "Guard", "My partner went in yesterday with just a flashlight. ...That was the last I saw of him." },
			{ JP("警備員"), JP("奥の壁には白い糸がびっしり張ってたらしい。それと――頭蓋骨が、天井から下がってたって。"), "Guard", "He said the walls were covered in white threads. And skulls... hanging from the ceiling." },
			{ JP("警備員"), JP("このトンネルは昔、北の地下施設につながってたって噂もある。何の研究をしてたのかは、誰も知らない。"), "Guard", "Rumor is this tunnel once connected to some facility up north. Nobody knows what they were researching." },
			{ JP("警備員"), JP("……悪いことは言わない。音を立てるな。何かが見えたら、しゃがんで息を殺せ。"), "Guard", "...Take my advice. Make no noise. If you see anything, crouch and hold your breath." },
			{ JP("警備員"), JP("俺はここで待ってる。三十分たって戻らなかったら……いや、なんでもない。気をつけてな。"), "Guard", "I'll wait here. If you're not back in thirty minutes... never mind. Be careful." },
		};
		return lines[(i >= 0 && i < kPrologueLines) ? i : 0];
	}
}

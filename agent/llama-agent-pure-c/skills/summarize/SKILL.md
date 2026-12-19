---
name: summarize
description: Condense long text or code into clear key points. Use when the user asks to summarize, shorten, or extract the essence of a document, conversation, or code file.
whenToUse: summarization, TL;DR, condensing long content
metadata:
  version: "1.0"
  source: Oumia.c built-in example
user-invocable: true
---

# Summarize

Turn verbose input into a concise, faithful summary.

## Steps
1. Read the full input; identify the main topic and intent.
2. Extract the key points — facts, decisions, conclusions, and open questions.
3. Drop filler, repetition, and examples that do not change the meaning.
4. Write a short summary preserving the original wording for critical terms.

## Output format
- Lead with a one-sentence TL;DR.
- Then list 3–7 key points as bullet items.
- Keep proper nouns, numbers, and code identifiers exactly as given.
- Do not add opinions or information not present in the source.

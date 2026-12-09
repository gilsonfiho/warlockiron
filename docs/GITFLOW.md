# Gitflow

## Branches

- `master`: produção. Só recebe merges de `release/*` (e `hotfix/*`).
- `develop`: integração.
- `feature/<nome-curto>`: nasce de `develop`, volta para `develop` por PR.
- `release/x.y.z`: nasce de `develop`, PR para `master`, depois merge de volta em `develop`.

## Regras

1. Merge sempre com merge commit (sem squash, sem rebase).
2. Commits curtos em português, Conventional Commits: `feat:`, `fix:`, `docs:`, `test:`, `chore:`, `refactor:`, `build:`, `ci:`.
3. PR com título simples e descrição com as seções: Contexto, O que foi feito, Como testar, Prints ou observações, Próximos passos.
4. Antes do PR: compila sem warnings relevantes e passa no CTest.
5. Sem assinaturas ou coautoria automáticas em commits, PRs, tags ou releases.

## Release

```bash
git checkout develop && git checkout -b release/x.y.z
# atualizar versão no CMakeLists.txt e CHANGELOG.md
gh pr create --base master --head release/x.y.z
# após o merge:
git checkout master && git pull
git tag -a vx.y.z -m "WarlockIron x.y.z"
git push origin vx.y.z
git checkout develop && git merge --no-ff master && git push
gh release create vx.y.z WarlockIron-x.y.z-windows-x64.zip --title "WarlockIron x.y.z" --notes-file CHANGELOG.md
```

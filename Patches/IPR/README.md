# Changes to IPR

`script/fetch_ipr.py` applies these patches, in order, to the commit of [IPR](https://github.com/ktiays/IPR) it fetches. They are the commits of the `uikit` branch of a local checkout at `External/IPR`, exported with:

```sh
git -C External/IPR format-patch --no-signature --zero-commit -o ../../Patches/IPR 76ece46c9291313af4d88670a339e20ab226c6bd..uikit
```

To move to a newer IPR, rebase that branch, export it again, and change the commit in `script/fetch_ipr.py`, `CMakeLists.txt` and here.
